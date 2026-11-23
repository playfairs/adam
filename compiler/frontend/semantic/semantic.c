#include "adam/semantic.h"

#include "adam/diagnostics.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  const char *name;
  AdamType type;
  bool initialized;
  bool mutable;
  size_t scope_id;
} Local;

static bool same_name(const char *left, const char *right) {
  return strcmp(left, right) == 0;
}

static AdamFunction *find_function(AdamProgram *program, const char *name) {
  for (size_t i = 0; i < program->function_count; i++) {
    if (same_name(program->functions[i].name, name))
      return &program->functions[i];
  }
  return NULL;
}

static Local *find_local(Local *locals, size_t count, const char *name,
                         size_t *index) {
  for (size_t i = count; i > 0; i--) {
    size_t candidate = i - 1;
    if (locals[candidate].name != NULL &&
        same_name(locals[candidate].name, name)) {
      if (index != NULL)
        *index = candidate;
      return &locals[candidate];
    }
  }
  return NULL;
}

static const char *type_name(AdamType type) {
  switch (type) {
  case ADAM_TYPE_I8:
    return "i8";
  case ADAM_TYPE_I16:
    return "i16";
  case ADAM_TYPE_I32:
    return "i32";
  case ADAM_TYPE_I64:
    return "i64";
  case ADAM_TYPE_U8:
    return "u8";
  case ADAM_TYPE_U16:
    return "u16";
  case ADAM_TYPE_U32:
    return "u32";
  case ADAM_TYPE_U64:
    return "u64";
  case ADAM_TYPE_BOOL:
    return "bool";
  case ADAM_TYPE_VOID:
    return "void";
  case ADAM_TYPE_I8_POINTER:
    return "i8*";
  case ADAM_TYPE_I16_POINTER:
    return "i16*";
  case ADAM_TYPE_I32_POINTER:
    return "i32*";
  case ADAM_TYPE_I64_POINTER:
    return "i64*";
  case ADAM_TYPE_U8_POINTER:
    return "u8*";
  case ADAM_TYPE_U16_POINTER:
    return "u16*";
  case ADAM_TYPE_U32_POINTER:
    return "u32*";
  case ADAM_TYPE_U64_POINTER:
    return "u64*";
  case ADAM_TYPE_BOOL_POINTER:
    return "bool*";
  case ADAM_TYPE_INVALID:
    return "invalid";
  }
  return "invalid";
}

static bool integer_type(AdamType type) {
  return type >= ADAM_TYPE_I8 && type <= ADAM_TYPE_U64;
}

static bool pointer_type(AdamType type) {
  return type >= ADAM_TYPE_I8_POINTER && type <= ADAM_TYPE_BOOL_POINTER;
}

static AdamType pointer_to(AdamType type) {
  switch (type) {
  case ADAM_TYPE_I8:
    return ADAM_TYPE_I8_POINTER;
  case ADAM_TYPE_I16:
    return ADAM_TYPE_I16_POINTER;
  case ADAM_TYPE_I32:
    return ADAM_TYPE_I32_POINTER;
  case ADAM_TYPE_I64:
    return ADAM_TYPE_I64_POINTER;
  case ADAM_TYPE_U8:
    return ADAM_TYPE_U8_POINTER;
  case ADAM_TYPE_U16:
    return ADAM_TYPE_U16_POINTER;
  case ADAM_TYPE_U32:
    return ADAM_TYPE_U32_POINTER;
  case ADAM_TYPE_U64:
    return ADAM_TYPE_U64_POINTER;
  case ADAM_TYPE_BOOL:
    return ADAM_TYPE_BOOL_POINTER;
  default:
    return ADAM_TYPE_INVALID;
  }
}

static AdamType pointee_type(AdamType type) {
  switch (type) {
  case ADAM_TYPE_I8_POINTER:
    return ADAM_TYPE_I8;
  case ADAM_TYPE_I16_POINTER:
    return ADAM_TYPE_I16;
  case ADAM_TYPE_I32_POINTER:
    return ADAM_TYPE_I32;
  case ADAM_TYPE_I64_POINTER:
    return ADAM_TYPE_I64;
  case ADAM_TYPE_U8_POINTER:
    return ADAM_TYPE_U8;
  case ADAM_TYPE_U16_POINTER:
    return ADAM_TYPE_U16;
  case ADAM_TYPE_U32_POINTER:
    return ADAM_TYPE_U32;
  case ADAM_TYPE_U64_POINTER:
    return ADAM_TYPE_U64;
  case ADAM_TYPE_BOOL_POINTER:
    return ADAM_TYPE_BOOL;
  default:
    return ADAM_TYPE_INVALID;
  }
}

static bool signed_integer_type(AdamType type) {
  return type >= ADAM_TYPE_I8 && type <= ADAM_TYPE_I64;
}

static unsigned integer_width(AdamType type) {
  switch (type) {
  case ADAM_TYPE_I8:
  case ADAM_TYPE_U8:
    return 8;
  case ADAM_TYPE_I16:
  case ADAM_TYPE_U16:
    return 16;
  case ADAM_TYPE_I32:
  case ADAM_TYPE_U32:
    return 32;
  case ADAM_TYPE_I64:
  case ADAM_TYPE_U64:
    return 64;
  default:
    return 0;
  }
}

static bool integer_fits_type(uint64_t magnitude, bool negative,
                              AdamType type) {
  unsigned bits = integer_width(type);
  if (bits == 0)
    return false;
  if (!signed_integer_type(type)) {
    uint64_t maximum = bits == 64 ? UINT64_MAX : (UINT64_C(1) << bits) - 1;
    return !negative && magnitude <= maximum;
  }
  uint64_t sign_bit = UINT64_C(1) << (bits - 1);
  return negative ? magnitude <= sign_bit : magnitude < sign_bit;
}

static AdamType analyze_expression(AdamSource *source, AdamProgram *program,
                                   Local *locals, size_t local_count,
                                   AdamExpression *expression,
                                   AdamType expected_type) {
  if (expression == NULL)
    return ADAM_TYPE_INVALID;
  if (expression->kind == ADAM_EXPR_INTEGER) {
    AdamType type =
        expected_type == ADAM_TYPE_INVALID ? ADAM_TYPE_I64 : expected_type;
    if (!integer_type(type)) {
      adam_diagnostic(source, expression->location, "type error",
                      "integer literal cannot initialize %s", type_name(type));
      return ADAM_TYPE_INVALID;
    }
    if (!integer_fits_type(expression->as.integer, expression->integer_negative,
                           type)) {
      adam_diagnostic(source, expression->location, "type error",
                      "integer literal is outside the range of %s",
                      type_name(type));
      return ADAM_TYPE_INVALID;
    }
    expression->type = type;
    return expression->type;
  }
  if (expression->kind == ADAM_EXPR_BOOLEAN) {
    expression->type = ADAM_TYPE_BOOL;
    return expression->type;
  }
  if (expression->kind == ADAM_EXPR_VARIABLE) {
    size_t index = 0;
    Local *local = find_local(locals, local_count, expression->as.name, &index);
    if (local == NULL) {
      adam_diagnostic(source, expression->location, "semantic error",
                      "unknown variable '%s'", expression->as.name);
      return ADAM_TYPE_INVALID;
    }
    if (!local->initialized) {
      adam_diagnostic(source, expression->location, "semantic error",
                      "variable '%s' may be used before it is initialized",
                      expression->as.name);
      return ADAM_TYPE_INVALID;
    }
    expression->local_index = index;
    expression->type = local->type;
    return expression->type;
  }

  if (expression->kind == ADAM_EXPR_ADDRESS_OF) {
    AdamType value_type =
        analyze_expression(source, program, locals, local_count,
                           expression->as.operand, ADAM_TYPE_INVALID);
    if (value_type == ADAM_TYPE_INVALID)
      return ADAM_TYPE_INVALID;
    expression->local_index = expression->as.operand->local_index;
    if (!locals[expression->local_index].mutable) {
      adam_diagnostic(source, expression->location, "semantic error",
                      "cannot take the address of immutable binding '%s'",
                      expression->as.operand->as.name);
      return ADAM_TYPE_INVALID;
    }
    expression->type = pointer_to(value_type);
    if (expression->type == ADAM_TYPE_INVALID) {
      adam_diagnostic(source, expression->location, "type error",
                      "taking the address of a pointer is not supported");
      return ADAM_TYPE_INVALID;
    }
    return expression->type;
  }

  if (expression->kind == ADAM_EXPR_DEREFERENCE) {
    AdamType pointer =
        analyze_expression(source, program, locals, local_count,
                           expression->as.operand, ADAM_TYPE_INVALID);
    if (!pointer_type(pointer)) {
      if (pointer != ADAM_TYPE_INVALID)
        adam_diagnostic(source, expression->location, "type error",
                        "dereference requires a typed pointer");
      return ADAM_TYPE_INVALID;
    }
    expression->type = pointee_type(pointer);
    return expression->type;
  }

  if (expression->kind == ADAM_EXPR_NEGATE) {
    AdamType operand_type =
        analyze_expression(source, program, locals, local_count,
                           expression->as.operand, expected_type);
    if (operand_type == ADAM_TYPE_INVALID)
      return ADAM_TYPE_INVALID;
    if (!integer_type(operand_type)) {
      adam_diagnostic(source, expression->location, "type error",
                      "unary '-' requires an integer operand");
      return ADAM_TYPE_INVALID;
    }
    expression->type = operand_type;
    return expression->type;
  }

  if (expression->kind == ADAM_EXPR_NOT) {
    AdamType operand_type =
        analyze_expression(source, program, locals, local_count,
                           expression->as.operand, ADAM_TYPE_BOOL);
    if (operand_type == ADAM_TYPE_INVALID)
      return ADAM_TYPE_INVALID;
    if (operand_type != ADAM_TYPE_BOOL) {
      adam_diagnostic(source, expression->location, "type error",
                      "logical '!' requires a bool operand");
      return ADAM_TYPE_INVALID;
    }
    expression->type = ADAM_TYPE_BOOL;
    return expression->type;
  }

  if (expression->kind == ADAM_EXPR_BINARY) {
    AdamBinaryOperator operation = expression->as.binary.operation;
    bool arithmetic =
        operation == ADAM_BINARY_ADD || operation == ADAM_BINARY_SUB ||
        operation == ADAM_BINARY_MUL || operation == ADAM_BINARY_DIV;
    bool logical = operation == ADAM_BINARY_AND || operation == ADAM_BINARY_OR;
    AdamType operand_expected = logical ? ADAM_TYPE_BOOL
                                : arithmetic && integer_type(expected_type)
                                    ? expected_type
                                    : ADAM_TYPE_INVALID;
    AdamType left_type =
        analyze_expression(source, program, locals, local_count,
                           expression->as.binary.left, operand_expected);
    AdamType right_expected = logical ? ADAM_TYPE_BOOL : left_type;
    AdamType right_type =
        analyze_expression(source, program, locals, local_count,
                           expression->as.binary.right, right_expected);
    if (left_type == ADAM_TYPE_INVALID || right_type == ADAM_TYPE_INVALID)
      return ADAM_TYPE_INVALID;
    if (left_type != right_type) {
      adam_diagnostic(source, expression->as.binary.right->location,
                      "type error",
                      "binary operands have different types: %s and %s",
                      type_name(left_type), type_name(right_type));
      return ADAM_TYPE_INVALID;
    }
    if (arithmetic && (!integer_type(left_type) || !integer_type(right_type))) {
      adam_diagnostic(source, expression->location, "type error",
                      "arithmetic operators require integer operands");
      return ADAM_TYPE_INVALID;
    }
    if (logical &&
        (left_type != ADAM_TYPE_BOOL || right_type != ADAM_TYPE_BOOL)) {
      adam_diagnostic(source, expression->location, "type error",
                      "logical operators require bool operands");
      return ADAM_TYPE_INVALID;
    }
    if (!arithmetic && !logical) {
      bool equality =
          operation == ADAM_BINARY_EQUAL || operation == ADAM_BINARY_NOT_EQUAL;
      if ((!integer_type(left_type) &&
           !(equality &&
             (left_type == ADAM_TYPE_BOOL || pointer_type(left_type)))) ||
          (!integer_type(right_type) &&
           !(equality &&
             (right_type == ADAM_TYPE_BOOL || pointer_type(right_type))))) {
        adam_diagnostic(source, expression->location, "type error",
                        "comparison operators require matching integer "
                        "operands, or bool/pointer operands with == or !=");
        return ADAM_TYPE_INVALID;
      }
    }
    if (expression->as.binary.operation == ADAM_BINARY_DIV &&
        expression->as.binary.right->kind == ADAM_EXPR_INTEGER &&
        expression->as.binary.right->as.integer == 0) {
      adam_diagnostic(source, expression->as.binary.right->location,
                      "semantic error", "division by constant zero");
      return ADAM_TYPE_INVALID;
    }
    expression->type = arithmetic ? left_type : ADAM_TYPE_BOOL;
    return expression->type;
  }

  AdamFunction *callee = find_function(program, expression->as.call.name);
  if (callee == NULL) {
    adam_diagnostic(source, expression->location, "semantic error",
                    "unknown function '%s'", expression->as.call.name);
    return ADAM_TYPE_INVALID;
  }
  bool valid = true;
  if (expression->as.call.argument_count != callee->parameter_count) {
    adam_diagnostic(source, expression->location, "semantic error",
                    "function '%s' expects %zu argument%s but received %zu",
                    callee->name, callee->parameter_count,
                    callee->parameter_count == 1 ? "" : "s",
                    expression->as.call.argument_count);
    valid = false;
  }
  size_t count = expression->as.call.argument_count < callee->parameter_count
                     ? expression->as.call.argument_count
                     : callee->parameter_count;
  for (size_t i = 0; i < expression->as.call.argument_count; i++) {
    AdamType argument_expected =
        i < count ? callee->parameters[i].type : ADAM_TYPE_INVALID;
    AdamType argument_type =
        analyze_expression(source, program, locals, local_count,
                           expression->as.call.arguments[i], argument_expected);
    if (i < count && argument_type != ADAM_TYPE_INVALID &&
        argument_type != callee->parameters[i].type) {
      adam_diagnostic(
          source, expression->as.call.arguments[i]->location, "type error",
          "argument %zu of '%s' has type %s; expected %s", i + 1, callee->name,
          type_name(argument_type), type_name(callee->parameters[i].type));
      valid = false;
    }
    if (argument_type == ADAM_TYPE_INVALID)
      valid = false;
  }
  if (!valid)
    return ADAM_TYPE_INVALID;
  expression->type = callee->return_type;
  return expression->type;
}

static bool check_type(AdamSource *source, AdamLocation location,
                       AdamType actual, AdamType expected,
                       const char *description) {
  if (actual == ADAM_TYPE_INVALID || actual == expected)
    return actual != ADAM_TYPE_INVALID;
  adam_diagnostic(source, location, "type error", "%s has type %s; expected %s",
                  description, type_name(actual), type_name(expected));
  return false;
}

static bool check_expression_type(AdamSource *source,
                                  AdamExpression *expression, AdamType actual,
                                  AdamType expected, const char *description) {
  return check_type(source, expression->location, actual, expected,
                    description);
}

static bool analyze_block(AdamSource *source, AdamProgram *program,
                          AdamFunction *function, AdamStatement *statements,
                          size_t statement_count, Local *locals,
                          size_t loop_depth, bool clear_locals);

static bool same_scope_declaration(const Local *locals, size_t count,
                                   size_t scope_id, const char *name) {
  for (size_t i = 0; i < count; i++) {
    if (locals[i].name != NULL && locals[i].scope_id == scope_id &&
        same_name(locals[i].name, name))
      return true;
  }
  return false;
}

static bool analyze_statement(AdamSource *source, AdamProgram *program,
                              AdamFunction *function, AdamStatement *statement,
                              Local *locals, size_t loop_depth) {
  switch (statement->kind) {
  case ADAM_STATEMENT_DECLARATION: {
    size_t index = statement->as.declaration.local_index;
    if (statement->as.declaration.type == ADAM_TYPE_VOID) {
      adam_diagnostic(source, statement->as.declaration.name_location,
                      "type error", "variables cannot have type void");
      return false;
    }
    if (same_scope_declaration(locals, function->local_count,
                               statement->as.declaration.scope_id,
                               statement->as.declaration.name)) {
      adam_diagnostic(source, statement->as.declaration.name_location,
                      "semantic error", "duplicate declaration of '%s'",
                      statement->as.declaration.name);
      return false;
    }
    Local *local = &locals[index];
    *local = (Local){.name = statement->as.declaration.name,
                     .type = statement->as.declaration.type,
                     .initialized = false,
                     .mutable = statement->as.declaration.mutable,
                     .scope_id = statement->as.declaration.scope_id};
    if (statement->as.declaration.initializer == NULL) {
      if (!local->mutable) {
        adam_diagnostic(source, statement->as.declaration.name_location,
                        "semantic error",
                        "immutable binding '%s' requires an initializer",
                        statement->as.declaration.name);
        return false;
      }
      return true;
    }
    AdamType value_type =
        analyze_expression(source, program, locals, function->local_count,
                           statement->as.declaration.initializer, local->type);
    if (value_type == ADAM_TYPE_INVALID)
      return false;
    if (local->type == ADAM_TYPE_INVALID) {
      local->type = value_type;
      statement->as.declaration.type = value_type;
    }
    if (!check_expression_type(source, statement->as.declaration.initializer,
                               value_type, local->type, "initializer"))
      return false;
    local->initialized = true;
    return true;
  }
  case ADAM_STATEMENT_ASSIGNMENT: {
    size_t index = 0;
    Local *local = find_local(locals, function->local_count,
                              statement->as.assignment.name, &index);
    if (local == NULL) {
      adam_diagnostic(source, statement->location, "semantic error",
                      "unknown variable '%s'", statement->as.assignment.name);
      return false;
    }
    if (!local->mutable) {
      adam_diagnostic(source, statement->as.assignment.name_location,
                      "semantic error",
                      "cannot assign to immutable binding '%s'",
                      statement->as.assignment.name);
      return false;
    }
    statement->as.assignment.local_index = index;
    AdamType value_type =
        analyze_expression(source, program, locals, function->local_count,
                           statement->as.assignment.value, local->type);
    if (!check_expression_type(source, statement->as.assignment.value,
                               value_type, local->type, "assignment"))
      return false;
    local->initialized = true;
    return true;
  }
  case ADAM_STATEMENT_ARITHMETIC: {
    size_t index = 0;
    Local *local = find_local(locals, function->local_count,
                              statement->as.arithmetic.destination, &index);
    if (local == NULL) {
      adam_diagnostic(source, statement->as.arithmetic.destination_location,
                      "semantic error", "unknown variable '%s'",
                      statement->as.arithmetic.destination);
      return false;
    }
    statement->as.arithmetic.local_index = index;
    bool valid = true;
    if (!local->mutable) {
      adam_diagnostic(source, statement->as.arithmetic.destination_location,
                      "semantic error",
                      "cannot assign to immutable binding '%s'",
                      statement->as.arithmetic.destination);
      valid = false;
    }
    if (!integer_type(local->type)) {
      adam_diagnostic(source, statement->as.arithmetic.destination_location,
                      "type error",
                      "arithmetic instruction requires an "
                      "integer destination");
      valid = false;
    }
    if (!local->initialized) {
      adam_diagnostic(source, statement->as.arithmetic.destination_location,
                      "semantic error",
                      "variable '%s' may be used before it is initialized",
                      statement->as.arithmetic.destination);
      valid = false;
    }
    AdamType source_type =
        analyze_expression(source, program, locals, function->local_count,
                           statement->as.arithmetic.source, local->type);
    if (!check_expression_type(source, statement->as.arithmetic.source,
                               source_type, local->type, "arithmetic operand"))
      valid = false;
    if (statement->as.arithmetic.operation == ADAM_ARITHMETIC_DIV &&
        statement->as.arithmetic.source->kind == ADAM_EXPR_INTEGER &&
        statement->as.arithmetic.source->as.integer == 0) {
      adam_diagnostic(source, statement->as.arithmetic.source->location,
                      "semantic error", "division by constant zero");
      valid = false;
    }
    return valid;
  }
  case ADAM_STATEMENT_CALL:
    return analyze_expression(source, program, locals, function->local_count,
                              statement->as.call,
                              ADAM_TYPE_INVALID) != ADAM_TYPE_INVALID;
  case ADAM_STATEMENT_DEREFERENCE_ASSIGNMENT: {
    AdamType pointer = analyze_expression(
        source, program, locals, function->local_count,
        statement->as.dereference_assignment.pointer, ADAM_TYPE_INVALID);
    if (!pointer_type(pointer)) {
      if (pointer != ADAM_TYPE_INVALID)
        adam_diagnostic(source, statement->location, "type error",
                        "dereference assignment requires a typed pointer");
      return false;
    }
    AdamType target_type = pointee_type(pointer);
    AdamType value_type = analyze_expression(
        source, program, locals, function->local_count,
        statement->as.dereference_assignment.value, target_type);
    return check_expression_type(
        source, statement->as.dereference_assignment.value, value_type,
        target_type, "dereference assignment");
  }
  case ADAM_STATEMENT_RETURN: {
    if (function->return_type == ADAM_TYPE_VOID) {
      if (statement->as.return_value != NULL) {
        adam_diagnostic(source, statement->location, "type error",
                        "void functions cannot return a value");
        return false;
      }
      return true;
    }
    if (statement->as.return_value == NULL) {
      adam_diagnostic(source, statement->location, "type error",
                      "non-void functions must return a value");
      return false;
    }
    AdamType return_type =
        analyze_expression(source, program, locals, function->local_count,
                           statement->as.return_value, function->return_type);
    return check_expression_type(source, statement->as.return_value,
                                 return_type, function->return_type,
                                 "return value");
  }
  case ADAM_STATEMENT_IF: {
    AdamType condition_type =
        analyze_expression(source, program, locals, function->local_count,
                           statement->as.conditional.condition, ADAM_TYPE_BOOL);
    bool valid =
        check_type(source, statement->as.conditional.condition->location,
                   condition_type, ADAM_TYPE_BOOL, "if condition");
    size_t count = function->local_count == 0 ? 1 : function->local_count;
    Local *before = malloc(count * sizeof(*before));
    Local *then_state = malloc(count * sizeof(*then_state));
    Local *else_state = malloc(count * sizeof(*else_state));
    if (before == NULL || then_state == NULL || else_state == NULL) {
      free(before);
      free(then_state);
      free(else_state);
      adam_internal_error("semantic analysis",
                          "unable to allocate branch symbol snapshots");
      return false;
    }
    memcpy(before, locals, function->local_count * sizeof(*locals));
    if (!analyze_block(source, program, function,
                       statement->as.conditional.then_statements,
                       statement->as.conditional.then_count, locals, loop_depth,
                       true))
      valid = false;
    memcpy(then_state, locals, function->local_count * sizeof(*locals));
    memcpy(locals, before, function->local_count * sizeof(*locals));
    if (!analyze_block(source, program, function,
                       statement->as.conditional.else_statements,
                       statement->as.conditional.else_count, locals, loop_depth,
                       true))
      valid = false;
    memcpy(else_state, locals, function->local_count * sizeof(*locals));
    for (size_t i = 0; i < function->local_count; i++) {
      if (before[i].name != NULL) {
        locals[i] = before[i];
        locals[i].initialized =
            then_state[i].initialized && else_state[i].initialized;
      }
    }
    free(before);
    free(then_state);
    free(else_state);
    return valid;
  }
  case ADAM_STATEMENT_WHILE: {
    AdamType condition_type =
        analyze_expression(source, program, locals, function->local_count,
                           statement->as.loop.condition, ADAM_TYPE_BOOL);
    bool valid = check_type(source, statement->as.loop.condition->location,
                            condition_type, ADAM_TYPE_BOOL, "while condition");
    size_t count = function->local_count == 0 ? 1 : function->local_count;
    Local *before = malloc(count * sizeof(*before));
    if (before == NULL) {
      adam_internal_error("semantic analysis",
                          "unable to allocate loop symbol snapshot");
      return false;
    }
    memcpy(before, locals, function->local_count * sizeof(*locals));
    if (!analyze_block(source, program, function, statement->as.loop.statements,
                       statement->as.loop.statement_count, locals,
                       loop_depth + 1, true))
      valid = false;
    memcpy(locals, before, function->local_count * sizeof(*locals));
    free(before);
    return valid;
  }
  case ADAM_STATEMENT_BREAK:
  case ADAM_STATEMENT_CONTINUE:
    if (loop_depth == 0) {
      adam_diagnostic(source, statement->location, "semantic error",
                      "'%s' is only valid inside a loop",
                      statement->kind == ADAM_STATEMENT_BREAK ? "break"
                                                              : "continue");
      return false;
    }
    return true;
  }
  return false;
}

static bool analyze_block(AdamSource *source, AdamProgram *program,
                          AdamFunction *function, AdamStatement *statements,
                          size_t statement_count, Local *locals,
                          size_t loop_depth, bool clear_locals) {
  bool valid = true;
  for (size_t i = 0; i < statement_count; i++) {
    if (!analyze_statement(source, program, function, &statements[i], locals,
                           loop_depth))
      valid = false;
  }
  if (clear_locals) {
    for (size_t i = 0; i < statement_count; i++) {
      if (statements[i].kind == ADAM_STATEMENT_DECLARATION)
        locals[statements[i].as.declaration.local_index].name = NULL;
    }
  }
  return valid;
}

static bool block_returns(AdamStatement *statements, size_t statement_count);

static bool statement_returns(AdamStatement *statement) {
  if (statement->kind == ADAM_STATEMENT_RETURN)
    return true;
  if (statement->kind != ADAM_STATEMENT_IF ||
      statement->as.conditional.else_count == 0)
    return false;
  return block_returns(statement->as.conditional.then_statements,
                       statement->as.conditional.then_count) &&
         block_returns(statement->as.conditional.else_statements,
                       statement->as.conditional.else_count);
}

static bool block_returns(AdamStatement *statements, size_t statement_count) {
  return statement_count != 0 &&
         statement_returns(&statements[statement_count - 1]);
}

static bool analyze_function(AdamSource *source, AdamProgram *program,
                             AdamFunction *function) {
  Local *locals = calloc(function->local_count == 0 ? 1 : function->local_count,
                         sizeof(*locals));
  if (locals == NULL) {
    adam_internal_error("semantic analysis",
                        "unable to allocate local symbol table");
    return false;
  }
  bool valid = true;
  if (function->parameter_count > 8) {
    adam_diagnostic(source, function->location, "semantic error",
                    "functions may have at most eight parameters");
    valid = false;
  }
  for (size_t i = 0; i < function->parameter_count; i++) {
    AdamParameter *parameter = &function->parameters[i];
    if (parameter->type == ADAM_TYPE_VOID) {
      adam_diagnostic(source, parameter->location, "type error",
                      "parameters cannot have type void");
      valid = false;
    }
    for (size_t j = 0; j < i; j++) {
      if (same_name(parameter->name, function->parameters[j].name)) {
        adam_diagnostic(source, parameter->location, "semantic error",
                        "duplicate declaration of '%s'", parameter->name);
        valid = false;
      }
    }
    locals[parameter->local_index] =
        (Local){.name = parameter->name,
                .type = parameter->type,
                .initialized = true,
                .mutable = parameter->mutable,
                .scope_id = 0};
  }
  if (!analyze_block(source, program, function, function->statements,
                     function->statement_count, locals, 0, false))
    valid = false;
  if (!block_returns(function->statements, function->statement_count)) {
    adam_diagnostic(source, function->location, "semantic error",
                    function->return_type == ADAM_TYPE_VOID
                        ? "void function '%s' must return on every path"
                        : "function '%s' must return a value on every path",
                    function->name);
    valid = false;
  }
  free(locals);
  return valid;
}

bool adam_analyze(AdamSource *source, AdamProgram *program) {
  bool valid = true;
  for (size_t i = 0; i < program->function_count; i++) {
    for (size_t j = 0; j < i; j++) {
      if (same_name(program->functions[i].name, program->functions[j].name)) {
        adam_diagnostic(source, program->functions[i].location,
                        "semantic error", "duplicate function '%s'",
                        program->functions[i].name);
        valid = false;
      }
    }
  }
  AdamFunction *main_function = find_function(program, "main");
  if (main_function == NULL) {
    AdamLocation location = {0, 1, 1};
    adam_diagnostic(source, location, "semantic error",
                    "program must define 'fn main() -> i32'");
    valid = false;
  } else if (main_function->parameter_count != 0 ||
             main_function->return_type != ADAM_TYPE_I32) {
    adam_diagnostic(
        source, main_function->location, "semantic error",
        "entry function 'main' must have no parameters and return i32");
    valid = false;
  }
  for (size_t i = 0; i < program->function_count; i++) {
    if (!analyze_function(source, program, &program->functions[i]))
      valid = false;
  }
  return valid && !source->has_error;
}
