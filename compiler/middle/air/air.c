#include "adam/air.h"

#include "adam/diagnostics.h"
#include "adam/parser.h"

#include <stdlib.h>
#include <string.h>

static void destroy_expression(AdamAirExpression *expression);

static void destroy_instruction(AdamAirInstruction *instruction) {
  switch (instruction->kind) {
  case ADAM_AIR_DECLARATION:
    destroy_expression(instruction->as.declaration.initializer);
    break;
  case ADAM_AIR_ASSIGNMENT:
    destroy_expression(instruction->as.assignment.value);
    break;
  case ADAM_AIR_ARITHMETIC:
    destroy_expression(instruction->as.arithmetic.source);
    break;
  case ADAM_AIR_CALL_STATEMENT:
    destroy_expression(instruction->as.call);
    break;
  case ADAM_AIR_DEREFERENCE_ASSIGNMENT:
    destroy_expression(instruction->as.dereference_assignment.pointer);
    destroy_expression(instruction->as.dereference_assignment.value);
    break;
  case ADAM_AIR_RETURN:
    destroy_expression(instruction->as.return_value);
    break;
  case ADAM_AIR_IF:
    destroy_expression(instruction->as.conditional.condition);
    for (size_t i = 0; i < instruction->as.conditional.then_count; i++)
      destroy_instruction(&instruction->as.conditional.then_instructions[i]);
    for (size_t i = 0; i < instruction->as.conditional.else_count; i++)
      destroy_instruction(&instruction->as.conditional.else_instructions[i]);
    free(instruction->as.conditional.then_instructions);
    free(instruction->as.conditional.else_instructions);
    break;
  case ADAM_AIR_WHILE:
    destroy_expression(instruction->as.loop.condition);
    for (size_t i = 0; i < instruction->as.loop.instruction_count; i++)
      destroy_instruction(&instruction->as.loop.instructions[i]);
    free(instruction->as.loop.instructions);
    break;
  case ADAM_AIR_BREAK:
  case ADAM_AIR_CONTINUE:
    break;
  }
}

static void destroy_expression(AdamAirExpression *expression) {
  if (expression == NULL)
    return;
  if (expression->kind == ADAM_AIR_CALL) {
    free(expression->as.call.name);
    if (expression->as.call.arguments != NULL) {
      for (size_t i = 0; i < expression->as.call.argument_count; i++)
        destroy_expression(expression->as.call.arguments[i]);
    }
    free(expression->as.call.arguments);
  } else if (expression->kind == ADAM_AIR_BINARY) {
    destroy_expression(expression->as.binary.left);
    destroy_expression(expression->as.binary.right);
  } else if (expression->kind == ADAM_AIR_NEGATE) {
    destroy_expression(expression->as.operand);
  } else if (expression->kind == ADAM_AIR_NOT) {
    destroy_expression(expression->as.operand);
  } else if (expression->kind == ADAM_AIR_DEREFERENCE) {
    destroy_expression(expression->as.operand);
  }
  free(expression);
}

static AdamAirExpression *lower_expression(const AdamExpression *source) {
  AdamAirExpression *expression = calloc(1, sizeof(*expression));
  if (expression == NULL) {
    adam_internal_error("AIR lowering", "unable to allocate expression");
    return NULL;
  }
  expression->location = source->location;
  expression->type = source->type;
  expression->integer_negative = source->integer_negative;
  switch (source->kind) {
  case ADAM_EXPR_INTEGER:
    expression->kind = ADAM_AIR_INTEGER;
    expression->as.integer = source->as.integer;
    break;
  case ADAM_EXPR_BOOLEAN:
    expression->kind = ADAM_AIR_BOOLEAN;
    expression->as.boolean = source->as.boolean;
    break;
  case ADAM_EXPR_VARIABLE:
    expression->kind = ADAM_AIR_LOCAL;
    expression->as.local_index = source->local_index;
    break;
  case ADAM_EXPR_CALL:
    expression->kind = ADAM_AIR_CALL;
    expression->as.call.name =
        adam_copy_string(source->as.call.name, strlen(source->as.call.name));
    expression->as.call.argument_count = source->as.call.argument_count;
    if (expression->as.call.name == NULL) {
      adam_internal_error("AIR lowering", "unable to copy function name");
      destroy_expression(expression);
      return NULL;
    }
    if (expression->as.call.argument_count != 0) {
      expression->as.call.arguments =
          calloc(expression->as.call.argument_count,
                 sizeof(*expression->as.call.arguments));
      if (expression->as.call.arguments == NULL) {
        adam_internal_error("AIR lowering",
                            "unable to allocate call arguments");
        destroy_expression(expression);
        return NULL;
      }
      for (size_t i = 0; i < expression->as.call.argument_count; i++) {
        expression->as.call.arguments[i] =
            lower_expression(source->as.call.arguments[i]);
        if (expression->as.call.arguments[i] == NULL) {
          destroy_expression(expression);
          return NULL;
        }
      }
    }
    break;
  case ADAM_EXPR_ADDRESS_OF:
    expression->kind = ADAM_AIR_ADDRESS_OF;
    expression->as.local_index = source->local_index;
    break;
  case ADAM_EXPR_DEREFERENCE:
    expression->kind = ADAM_AIR_DEREFERENCE;
    expression->as.operand = lower_expression(source->as.operand);
    if (expression->as.operand == NULL) {
      destroy_expression(expression);
      return NULL;
    }
    break;
  case ADAM_EXPR_BINARY:
    expression->kind = ADAM_AIR_BINARY;
    expression->as.binary.operation = source->as.binary.operation;
    expression->as.binary.left = lower_expression(source->as.binary.left);
    expression->as.binary.right = lower_expression(source->as.binary.right);
    if (expression->as.binary.left == NULL ||
        expression->as.binary.right == NULL) {
      destroy_expression(expression);
      return NULL;
    }
    break;
  case ADAM_EXPR_NEGATE:
    expression->kind = ADAM_AIR_NEGATE;
    expression->as.operand = lower_expression(source->as.operand);
    if (expression->as.operand == NULL) {
      destroy_expression(expression);
      return NULL;
    }
    break;
  case ADAM_EXPR_NOT:
    expression->kind = ADAM_AIR_NOT;
    expression->as.operand = lower_expression(source->as.operand);
    if (expression->as.operand == NULL) {
      destroy_expression(expression);
      return NULL;
    }
    break;
  }
  return expression;
}

static void collect_local_types(const AdamStatement *statements, size_t count,
                                AdamType *local_types) {
  for (size_t i = 0; i < count; i++) {
    const AdamStatement *statement = &statements[i];
    switch (statement->kind) {
    case ADAM_STATEMENT_DECLARATION:
      local_types[statement->as.declaration.local_index] =
          statement->as.declaration.type;
      break;
    case ADAM_STATEMENT_IF:
      collect_local_types(statement->as.conditional.then_statements,
                          statement->as.conditional.then_count, local_types);
      collect_local_types(statement->as.conditional.else_statements,
                          statement->as.conditional.else_count, local_types);
      break;
    case ADAM_STATEMENT_WHILE:
      collect_local_types(statement->as.loop.statements,
                          statement->as.loop.statement_count, local_types);
      break;
    case ADAM_STATEMENT_ASSIGNMENT:
    case ADAM_STATEMENT_ARITHMETIC:
    case ADAM_STATEMENT_CALL:
    case ADAM_STATEMENT_DEREFERENCE_ASSIGNMENT:
    case ADAM_STATEMENT_RETURN:
    case ADAM_STATEMENT_BREAK:
    case ADAM_STATEMENT_CONTINUE:
      break;
    }
  }
}

static bool lower_instructions(const AdamStatement *statements, size_t count,
                               AdamAirInstruction **instructions) {
  if (count == 0)
    return true;
  *instructions = calloc(count, sizeof(**instructions));
  if (*instructions == NULL) {
    adam_internal_error("AIR lowering", "unable to allocate instructions");
    return false;
  }
  for (size_t i = 0; i < count; i++) {
    const AdamStatement *statement = &statements[i];
    AdamAirInstruction *instruction = &(*instructions)[i];
    instruction->location = statement->location;
    switch (statement->kind) {
    case ADAM_STATEMENT_DECLARATION:
      instruction->kind = ADAM_AIR_DECLARATION;
      instruction->as.declaration.destination =
          statement->as.declaration.local_index;
      if (statement->as.declaration.initializer != NULL) {
        instruction->as.declaration.initializer =
            lower_expression(statement->as.declaration.initializer);
        if (instruction->as.declaration.initializer == NULL)
          return false;
      }
      break;
    case ADAM_STATEMENT_ASSIGNMENT:
      instruction->kind = ADAM_AIR_ASSIGNMENT;
      instruction->as.assignment.destination =
          statement->as.assignment.local_index;
      instruction->as.assignment.value =
          lower_expression(statement->as.assignment.value);
      if (instruction->as.assignment.value == NULL)
        return false;
      break;
    case ADAM_STATEMENT_ARITHMETIC:
      instruction->kind = ADAM_AIR_ARITHMETIC;
      instruction->as.arithmetic.operation = statement->as.arithmetic.operation;
      instruction->as.arithmetic.destination =
          statement->as.arithmetic.local_index;
      instruction->as.arithmetic.source =
          lower_expression(statement->as.arithmetic.source);
      if (instruction->as.arithmetic.source == NULL)
        return false;
      break;
    case ADAM_STATEMENT_CALL:
      instruction->kind = ADAM_AIR_CALL_STATEMENT;
      instruction->as.call = lower_expression(statement->as.call);
      if (instruction->as.call == NULL)
        return false;
      break;
    case ADAM_STATEMENT_DEREFERENCE_ASSIGNMENT:
      instruction->kind = ADAM_AIR_DEREFERENCE_ASSIGNMENT;
      instruction->as.dereference_assignment.pointer =
          lower_expression(statement->as.dereference_assignment.pointer);
      instruction->as.dereference_assignment.value =
          lower_expression(statement->as.dereference_assignment.value);
      instruction->as.dereference_assignment.type =
          statement->as.dereference_assignment.value->type;
      if (instruction->as.dereference_assignment.pointer == NULL ||
          instruction->as.dereference_assignment.value == NULL)
        return false;
      break;
    case ADAM_STATEMENT_RETURN:
      instruction->kind = ADAM_AIR_RETURN;
      if (statement->as.return_value != NULL)
        instruction->as.return_value =
            lower_expression(statement->as.return_value);
      if (statement->as.return_value != NULL &&
          instruction->as.return_value == NULL)
        return false;
      break;
    case ADAM_STATEMENT_IF:
      instruction->kind = ADAM_AIR_IF;
      instruction->as.conditional.condition =
          lower_expression(statement->as.conditional.condition);
      instruction->as.conditional.then_count =
          statement->as.conditional.then_count;
      instruction->as.conditional.else_count =
          statement->as.conditional.else_count;
      if (instruction->as.conditional.condition == NULL ||
          !lower_instructions(statement->as.conditional.then_statements,
                              instruction->as.conditional.then_count,
                              &instruction->as.conditional.then_instructions) ||
          !lower_instructions(statement->as.conditional.else_statements,
                              instruction->as.conditional.else_count,
                              &instruction->as.conditional.else_instructions))
        return false;
      break;
    case ADAM_STATEMENT_WHILE:
      instruction->kind = ADAM_AIR_WHILE;
      instruction->as.loop.condition =
          lower_expression(statement->as.loop.condition);
      instruction->as.loop.instruction_count =
          statement->as.loop.statement_count;
      if (instruction->as.loop.condition == NULL ||
          !lower_instructions(statement->as.loop.statements,
                              instruction->as.loop.instruction_count,
                              &instruction->as.loop.instructions))
        return false;
      break;
    case ADAM_STATEMENT_BREAK:
      instruction->kind = ADAM_AIR_BREAK;
      break;
    case ADAM_STATEMENT_CONTINUE:
      instruction->kind = ADAM_AIR_CONTINUE;
      break;
    }
  }
  return true;
}

static void destroy_function(AdamAirFunction *function) {
  free(function->name);
  free(function->parameters);
  free(function->local_types);
  if (function->instructions != NULL) {
    for (size_t i = 0; i < function->instruction_count; i++)
      destroy_instruction(&function->instructions[i]);
  }
  free(function->instructions);
}

bool adam_lower_to_air(const AdamProgram *program, AdamAirProgram *air) {
  air->functions = calloc(program->function_count, sizeof(*air->functions));
  if (air->functions == NULL && program->function_count != 0) {
    adam_internal_error("AIR lowering", "unable to allocate function array");
    return false;
  }
  air->function_count = program->function_count;
  for (size_t i = 0; i < program->function_count; i++) {
    const AdamFunction *source = &program->functions[i];
    AdamAirFunction *function = &air->functions[i];
    function->return_type = source->return_type;
    function->parameter_count = source->parameter_count;
    function->local_count = source->local_count;
    function->instruction_count = source->statement_count;
    function->name = adam_copy_string(source->name, strlen(source->name));
    if (function->name == NULL) {
      adam_internal_error("AIR lowering", "unable to copy function name");
      adam_air_destroy(air);
      return false;
    }
    if (function->parameter_count != 0) {
      function->parameters =
          calloc(function->parameter_count, sizeof(*function->parameters));
      if (function->parameters == NULL) {
        adam_internal_error("AIR lowering", "unable to allocate parameters");
        adam_air_destroy(air);
        return false;
      }
      for (size_t j = 0; j < function->parameter_count; j++) {
        function->parameters[j].type = source->parameters[j].type;
        function->parameters[j].local_index = source->parameters[j].local_index;
      }
    }
    if (function->local_count != 0) {
      function->local_types =
          calloc(function->local_count, sizeof(*function->local_types));
      if (function->local_types == NULL) {
        adam_internal_error("AIR lowering", "unable to allocate local types");
        adam_air_destroy(air);
        return false;
      }
      for (size_t j = 0; j < source->parameter_count; j++)
        function->local_types[source->parameters[j].local_index] =
            source->parameters[j].type;
      collect_local_types(source->statements, source->statement_count,
                          function->local_types);
    }
    if (!lower_instructions(source->statements, source->statement_count,
                            &function->instructions)) {
      adam_air_destroy(air);
      return false;
    }
  }
  return true;
}

void adam_air_destroy(AdamAirProgram *air) {
  for (size_t i = 0; i < air->function_count; i++)
    destroy_function(&air->functions[i]);
  free(air->functions);
  air->functions = NULL;
  air->function_count = 0;
}
