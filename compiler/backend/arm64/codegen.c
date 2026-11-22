#include "adam/codegen.h"

#include "adam/diagnostics.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  char *data;
  size_t length;
  size_t capacity;
  size_t label;
  bool failed;
} Assembly;

static bool emit(Assembly *assembly, const char *format, ...) {
  if (assembly->failed)
    return false;
  va_list arguments;
  va_start(arguments, format);
  va_list copy;
  va_copy(copy, arguments);
  int needed = vsnprintf(NULL, 0, format, copy);
  va_end(copy);
  if (needed < 0) {
    va_end(arguments);
    assembly->failed = true;
    return false;
  }
  size_t required = assembly->length + (size_t)needed + 1;
  if (required > assembly->capacity) {
    size_t capacity = assembly->capacity == 0 ? 1024 : assembly->capacity;
    while (capacity < required)
      capacity *= 2;
    char *data = realloc(assembly->data, capacity);
    if (data == NULL) {
      va_end(arguments);
      assembly->failed = true;
      return false;
    }
    assembly->data = data;
    assembly->capacity = capacity;
  }
  vsnprintf(assembly->data + assembly->length,
            assembly->capacity - assembly->length, format, arguments);
  va_end(arguments);
  assembly->length += (size_t)needed;
  return true;
}

static const char *width(AdamType type) {
  return type == ADAM_TYPE_I32 ? "w" : "x";
}

static size_t local_offset(size_t index) { return (index + 1) * 8; }

static bool emit_load_local(Assembly *assembly, size_t index, AdamType type,
                            const char *reg) {
  size_t offset = local_offset(index);
  return emit(assembly,
              "    mov x16, #%zu\n    sub x16, x29, x16\n    ldr %s%s, [x16]\n",
              offset, width(type), reg);
}

static bool emit_store_local(Assembly *assembly, size_t index, AdamType type,
                             const char *reg) {
  size_t offset = local_offset(index);
  return emit(assembly,
              "    mov x16, #%zu\n    sub x16, x29, x16\n    str %s%s, [x16]\n",
              offset, width(type), reg);
}

static bool emit_integer(Assembly *assembly, int64_t value, const char *reg) {
  uint64_t bits = (uint64_t)value;
  bool emitted = false;
  for (unsigned shift = 0; shift < 64; shift += 16) {
    uint16_t part = (uint16_t)(bits >> shift);
    if (part != 0 || !emitted) {
      if (!emit(assembly, "    %s x%s, #%u, lsl #%u\n",
                emitted ? "movk" : "movz", reg, part, shift))
        return false;
      emitted = true;
    }
  }
  return true;
}

static bool emit_value(Assembly *assembly, const AdamAirExpression *expression,
                       const char *reg, const AdamAirProgram *air);

static bool emit_call(Assembly *assembly, const AdamAirExpression *expression,
                      const char *reg, const AdamAirProgram *air) {
  size_t count = expression->as.call.argument_count;
  if (count > 8) {
    adam_internal_error("ARM64 code generation",
                        "function calls support at most eight parameters");
    assembly->failed = true;
    return false;
  }
  for (size_t i = 0; i < count; i++) {
    if (!emit_value(assembly, expression->as.call.arguments[i], "9", air) ||
        !emit(assembly, "    sub sp, sp, #16\n    str x9, [sp]\n"))
      return false;
  }
  for (size_t i = 0; i < count; i++) {
    AdamType type = expression->as.call.arguments[i]->type;
    if (!emit(assembly, "    ldr %s%zu, [sp, #%zu]\n", width(type), i,
              (count - i - 1) * 16))
      return false;
  }
  if (!emit(assembly, "    bl _%s\n", expression->as.call.name))
    return false;
  if (count != 0 && !emit(assembly, "    add sp, sp, #%zu\n", count * 16))
    return false;
  return emit(assembly, "    mov %s%s, %s0\n", width(expression->type), reg,
              width(expression->type));
}

static bool emit_value(Assembly *assembly, const AdamAirExpression *expression,
                       const char *reg, const AdamAirProgram *air) {
  (void)air;
  switch (expression->kind) {
  case ADAM_AIR_INTEGER:
    return emit_integer(assembly, expression->as.integer, reg);
  case ADAM_AIR_LOCAL:
    return emit_load_local(assembly, expression->as.local_index,
                           expression->type, reg);
  case ADAM_AIR_CALL:
    return emit_call(assembly, expression, reg, air);
  }
  assembly->failed = true;
  return false;
}

static bool emit_function(Assembly *assembly, const AdamAirFunction *function,
                          const AdamAirProgram *air) {
  size_t frame_size = (function->local_count * 8 + 15) & ~(size_t)15;
  if (!emit(assembly,
            ".globl _%s\n.p2align 2\n_%s:\n"
            "    stp x29, x30, [sp, #-16]!\n    mov x29, sp\n",
            function->name, function->name))
    return false;
  if (frame_size != 0 &&
      !emit(assembly, "    mov x16, #%zu\n    sub sp, sp, x16\n", frame_size))
    return false;
  for (size_t i = 0; i < function->parameter_count; i++) {
    if (!emit_store_local(assembly, function->parameters[i].local_index,
                          function->parameters[i].type,
                          (char[2]){'0' + (char)i, '\0'}))
      return false;
  }
  for (size_t i = 0; i < function->instruction_count; i++) {
    const AdamAirInstruction *instruction = &function->instructions[i];
    switch (instruction->kind) {
    case ADAM_AIR_DECLARATION:
      if (instruction->as.declaration.initializer != NULL) {
        if (!emit_value(assembly, instruction->as.declaration.initializer, "9",
                        air) ||
            !emit_store_local(
                assembly, instruction->as.declaration.destination,
                function->local_types[instruction->as.declaration.destination],
                "9"))
          return false;
      }
      break;
    case ADAM_AIR_ASSIGNMENT: {
      AdamType type =
          function->local_types[instruction->as.assignment.destination];
      if (!emit_value(assembly, instruction->as.assignment.value, "9", air) ||
          !emit_store_local(assembly, instruction->as.assignment.destination,
                            type, "9"))
        return false;
      break;
    }
    case ADAM_AIR_ARITHMETIC: {
      size_t local_index = instruction->as.arithmetic.destination;
      AdamType type = function->local_types[local_index];
      if (!emit_value(assembly, instruction->as.arithmetic.source, "10", air) ||
          !emit_load_local(assembly, local_index, type, "9"))
        return false;
      if (instruction->as.arithmetic.operation == ADAM_ARITHMETIC_DIV) {
        size_t label = assembly->label++;
        if (!emit(assembly,
                  "    cbnz %s10, Ldivision_nonzero_%zu\n    brk "
                  "#0\nLdivision_nonzero_%zu:\n",
                  width(type), label, label))
          return false;
      }
      const char *operation =
          instruction->as.arithmetic.operation == ADAM_ARITHMETIC_ADD   ? "add"
          : instruction->as.arithmetic.operation == ADAM_ARITHMETIC_SUB ? "sub"
          : instruction->as.arithmetic.operation == ADAM_ARITHMETIC_MUL
              ? "mul"
              : "sdiv";
      if (!emit(assembly, "    %s %s9, %s9, %s10\n", operation, width(type),
                width(type), width(type)) ||
          !emit_store_local(assembly, local_index, type, "9"))
        return false;
      break;
    }
    case ADAM_AIR_RETURN:
      if (!emit_value(assembly, instruction->as.return_value, "0", air) ||
          !emit(assembly,
                "    mov sp, x29\n    ldp x29, x30, [sp], #16\n    ret\n"))
        return false;
      break;
    }
  }
  return true;
}

bool adam_generate_arm64(const AdamAirProgram *air, char **assembly_text) {
  Assembly assembly = {0};
  if (!emit(&assembly, ".section __TEXT,__text,regular,pure_instructions\n")) {
    free(assembly.data);
    adam_internal_error("ARM64 code generation",
                        "unable to allocate assembly output");
    return false;
  }
  for (size_t i = 0; i < air->function_count; i++) {
    if (!emit_function(&assembly, &air->functions[i], air))
      break;
  }
  if (assembly.failed) {
    free(assembly.data);
    adam_internal_error("ARM64 code generation", "unable to emit assembly");
    return false;
  }
  *assembly_text = assembly.data;
  return true;
}
