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
  return type == ADAM_TYPE_I64 || type == ADAM_TYPE_U64 ||
                 (type >= ADAM_TYPE_I8_POINTER &&
                  type <= ADAM_TYPE_BOOL_POINTER)
             ? "x"
             : "w";
}

static size_t local_offset(size_t index) { return (index + 1) * 8; }

static bool emit_normalize(Assembly *assembly, AdamType type, const char *reg) {
  switch (type) {
  case ADAM_TYPE_I8:
    return emit(assembly, "    sxtb w%s, w%s\n", reg, reg);
  case ADAM_TYPE_I16:
    return emit(assembly, "    sxth w%s, w%s\n", reg, reg);
  case ADAM_TYPE_U8:
    return emit(assembly, "    and w%s, w%s, #255\n", reg, reg);
  case ADAM_TYPE_U16:
    return emit(assembly, "    and w%s, w%s, #65535\n", reg, reg);
  default:
    return true;
  }
}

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

static bool emit_load_indirect(Assembly *assembly, AdamType type,
                               const char *reg) {
  const char *instruction = "ldr";
  if (type == ADAM_TYPE_I8)
    instruction = "ldrsb";
  else if (type == ADAM_TYPE_I16)
    instruction = "ldrsh";
  else if (type == ADAM_TYPE_U8)
    instruction = "ldrb";
  else if (type == ADAM_TYPE_U16)
    instruction = "ldrh";
  return emit(assembly, "    %s %s%s, [x11]\n", instruction, width(type), reg);
}

static bool emit_store_indirect(Assembly *assembly, AdamType type,
                                const char *reg) {
  const char *instruction =
      type == ADAM_TYPE_I8 || type == ADAM_TYPE_U8     ? "strb"
      : type == ADAM_TYPE_I16 || type == ADAM_TYPE_U16 ? "strh"
                                                       : "str";
  return emit(assembly, "    %s %s%s, [x11]\n", instruction, width(type), reg);
}

static bool emit_integer(Assembly *assembly, uint64_t bits, const char *reg) {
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

static bool is_unsigned(AdamType type) {
  return type >= ADAM_TYPE_U8 && type <= ADAM_TYPE_U64;
}

static const char *arithmetic_mnemonic(AdamArithmeticKind operation,
                                       AdamType type) {
  switch (operation) {
  case ADAM_ARITHMETIC_ADD:
    return "add";
  case ADAM_ARITHMETIC_SUB:
    return "sub";
  case ADAM_ARITHMETIC_MUL:
    return "mul";
  case ADAM_ARITHMETIC_DIV:
    return is_unsigned(type) ? "udiv" : "sdiv";
  }
  return NULL;
}

static const char *binary_mnemonic(AdamBinaryOperator operation,
                                   AdamType type) {
  switch (operation) {
  case ADAM_BINARY_ADD:
    return "add";
  case ADAM_BINARY_SUB:
    return "sub";
  case ADAM_BINARY_MUL:
    return "mul";
  case ADAM_BINARY_DIV:
    return is_unsigned(type) ? "udiv" : "sdiv";
  default:
    return NULL;
  }
}

static const char *comparison_condition(AdamBinaryOperator operation,
                                        AdamType type) {
  bool unsigned_type = is_unsigned(type);
  switch (operation) {
  case ADAM_BINARY_EQUAL:
    return "eq";
  case ADAM_BINARY_NOT_EQUAL:
    return "ne";
  case ADAM_BINARY_LESS:
    return unsigned_type ? "lo" : "lt";
  case ADAM_BINARY_LESS_EQUAL:
    return unsigned_type ? "ls" : "le";
  case ADAM_BINARY_GREATER:
    return unsigned_type ? "hi" : "gt";
  case ADAM_BINARY_GREATER_EQUAL:
    return unsigned_type ? "hs" : "ge";
  default:
    return NULL;
  }
}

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
  if (expression->type == ADAM_TYPE_VOID)
    return true;
  return emit(assembly, "    mov %s%s, %s0\n", width(expression->type), reg,
              width(expression->type));
}

static bool emit_value(Assembly *assembly, const AdamAirExpression *expression,
                       const char *reg, const AdamAirProgram *air) {
  switch (expression->kind) {
  case ADAM_AIR_INTEGER: {
    uint64_t value = expression->as.integer;
    if (expression->integer_negative)
      value = UINT64_C(0) - value;
    return emit_integer(assembly, value, reg) &&
           emit_normalize(assembly, expression->type, reg);
  }
  case ADAM_AIR_BOOLEAN:
    return emit_integer(assembly, expression->as.boolean ? 1 : 0, reg);
  case ADAM_AIR_LOCAL:
    return emit_load_local(assembly, expression->as.local_index,
                           expression->type, reg) &&
           emit_normalize(assembly, expression->type, reg);
  case ADAM_AIR_ADDRESS_OF:
    return emit(assembly,
                "    mov x16, #%zu\n    sub x16, x29, x16\n"
                "    mov x%s, x16\n",
                local_offset(expression->as.local_index), reg);
  case ADAM_AIR_DEREFERENCE: {
    AdamType type = expression->type;
    return emit_value(assembly, expression->as.operand, "11", air) &&
           emit_load_indirect(assembly, type, reg) &&
           emit_normalize(assembly, type, reg);
  }
  case ADAM_AIR_CALL:
    return emit_call(assembly, expression, reg, air);
  case ADAM_AIR_NEGATE:
    return emit_value(assembly, expression->as.operand, reg, air) &&
           emit(assembly, "    neg %s%s, %s%s\n", width(expression->type), reg,
                width(expression->type), reg) &&
           emit_normalize(assembly, expression->type, reg);
  case ADAM_AIR_NOT:
    return emit_value(assembly, expression->as.operand, reg, air) &&
           emit(assembly, "    cmp w%s, #0\n    cset w%s, eq\n", reg, reg);
  case ADAM_AIR_BINARY: {
    AdamBinaryOperator operation = expression->as.binary.operation;
    if (operation == ADAM_BINARY_AND || operation == ADAM_BINARY_OR) {
      size_t label = assembly->label++;
      const char *branch = operation == ADAM_BINARY_AND ? "cbz" : "cbnz";
      int short_value = operation == ADAM_BINARY_AND ? 0 : 1;
      if (!emit_value(assembly, expression->as.binary.left, "9", air) ||
          !emit(assembly, "    %s w9, Llogic_short_%zu\n", branch, label) ||
          !emit_value(assembly, expression->as.binary.right, "10", air) ||
          !emit(assembly,
                "    cmp w10, #0\n    cset w9, ne\n"
                "    b Llogic_end_%zu\n"
                "Llogic_short_%zu:\n    mov w9, #%d\n"
                "Llogic_end_%zu:\n    mov w%s, w9\n",
                label, label, short_value, label, reg))
        return false;
      return true;
    }
    if (!emit_value(assembly, expression->as.binary.left, "9", air) ||
        !emit(assembly, "    sub sp, sp, #16\n    str x9, [sp]\n") ||
        !emit_value(assembly, expression->as.binary.right, "10", air) ||
        !emit(assembly, "    ldr x9, [sp]\n    add sp, sp, #16\n"))
      return false;
    if (operation == ADAM_BINARY_DIV) {
      size_t label = assembly->label++;
      if (!emit(assembly,
                "    cbnz %s10, Ldivision_nonzero_%zu\n    brk "
                "#0\nLdivision_nonzero_%zu:\n",
                width(expression->as.binary.left->type), label, label))
        return false;
    }
    if (operation == ADAM_BINARY_ADD || operation == ADAM_BINARY_SUB ||
        operation == ADAM_BINARY_MUL || operation == ADAM_BINARY_DIV) {
      const char *operation_width = width(expression->type);
      return emit(assembly, "    %s %s9, %s9, %s10\n",
                  binary_mnemonic(operation, expression->type), operation_width,
                  operation_width, operation_width) &&
             emit_normalize(assembly, expression->type, "9") &&
             emit(assembly, "    mov %s%s, %s9\n", operation_width, reg,
                  operation_width);
    }
    return emit(
        assembly, "    cmp %s9, %s10\n    cset w%s, %s\n",
        width(expression->as.binary.left->type),
        width(expression->as.binary.right->type), reg,
        comparison_condition(operation, expression->as.binary.left->type));
  }
  }
  assembly->failed = true;
  return false;
}

typedef struct {
  size_t start;
  size_t end;
} LoopLabels;

static bool emit_instructions(Assembly *assembly,
                              const AdamAirFunction *function,
                              const AdamAirProgram *air,
                              const AdamAirInstruction *instructions,
                              size_t instruction_count,
                              const LoopLabels *loop) {
  for (size_t i = 0; i < instruction_count; i++) {
    const AdamAirInstruction *instruction = &instructions[i];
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
      if (!emit(assembly, "    %s %s9, %s9, %s10\n",
                arithmetic_mnemonic(instruction->as.arithmetic.operation, type),
                width(type), width(type), width(type)) ||
          !emit_normalize(assembly, type, "9") ||
          !emit_store_local(assembly, local_index, type, "9"))
        return false;
      break;
    }
    case ADAM_AIR_CALL_STATEMENT:
      if (!emit_value(assembly, instruction->as.call, "9", air))
        return false;
      break;
    case ADAM_AIR_DEREFERENCE_ASSIGNMENT: {
      AdamType type = instruction->as.dereference_assignment.type;
      if (!emit_value(assembly, instruction->as.dereference_assignment.pointer,
                      "11", air) ||
          !emit(assembly, "    sub sp, sp, #16\n    str x11, [sp]\n") ||
          !emit_value(assembly, instruction->as.dereference_assignment.value,
                      "9", air) ||
          !emit(assembly, "    ldr x11, [sp]\n    add sp, sp, #16\n") ||
          !emit_store_indirect(assembly, type, "9"))
        return false;
      break;
    }
    case ADAM_AIR_RETURN:
      if ((instruction->as.return_value != NULL &&
           !emit_value(assembly, instruction->as.return_value, "0", air)) ||
          !emit(assembly,
                "    mov sp, x29\n    ldp x29, x30, [sp], #16\n    ret\n"))
        return false;
      break;
    case ADAM_AIR_IF: {
      size_t label = assembly->label++;
      const char *target =
          instruction->as.conditional.else_count == 0 ? "Lif_end" : "Lif_else";
      if (!emit_value(assembly, instruction->as.conditional.condition, "9",
                      air) ||
          !emit(assembly, "    cbz w9, %s_%zu\n", target, label) ||
          !emit_instructions(assembly, function, air,
                             instruction->as.conditional.then_instructions,
                             instruction->as.conditional.then_count, loop))
        return false;
      if (instruction->as.conditional.else_count != 0 &&
          (!emit(assembly, "    b Lif_end_%zu\nLif_else_%zu:\n", label,
                 label) ||
           !emit_instructions(assembly, function, air,
                              instruction->as.conditional.else_instructions,
                              instruction->as.conditional.else_count, loop)))
        return false;
      if (!emit(assembly, "Lif_end_%zu:\n", label))
        return false;
      break;
    }
    case ADAM_AIR_WHILE: {
      size_t label = assembly->label++;
      LoopLabels loop_labels = {label, label};
      if (!emit(assembly, "Lwhile_start_%zu:\n", label) ||
          !emit_value(assembly, instruction->as.loop.condition, "9", air) ||
          !emit(assembly, "    cbz w9, Lwhile_end_%zu\n", label) ||
          !emit_instructions(
              assembly, function, air, instruction->as.loop.instructions,
              instruction->as.loop.instruction_count, &loop_labels) ||
          !emit(assembly, "    b Lwhile_start_%zu\nLwhile_end_%zu:\n", label,
                label))
        return false;
      break;
    }
    case ADAM_AIR_BREAK:
      if (loop == NULL || !emit(assembly, "    b Lwhile_end_%zu\n", loop->end))
        return false;
      break;
    case ADAM_AIR_CONTINUE:
      if (loop == NULL ||
          !emit(assembly, "    b Lwhile_start_%zu\n", loop->start))
        return false;
      break;
    }
  }
  return true;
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
    char reg[2] = {(char)('0' + (char)i), '\0'};
    if (!emit_normalize(assembly, function->parameters[i].type, reg) ||
        !emit_store_local(assembly, function->parameters[i].local_index,
                          function->parameters[i].type, reg))
      return false;
  }
  return emit_instructions(assembly, function, air, function->instructions,
                           function->instruction_count, NULL);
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
