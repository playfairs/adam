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
  case ADAM_AIR_RETURN:
    destroy_expression(instruction->as.return_value);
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
  switch (source->kind) {
  case ADAM_EXPR_INTEGER:
    expression->kind = ADAM_AIR_INTEGER;
    expression->as.integer = source->as.integer;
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
  }
  return expression;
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
      for (size_t j = 0; j < source->statement_count; j++) {
        const AdamStatement *statement = &source->statements[j];
        if (statement->kind == ADAM_STATEMENT_DECLARATION)
          function->local_types[statement->as.declaration.local_index] =
              statement->as.declaration.type;
      }
    }
    if (function->instruction_count != 0) {
      function->instructions =
          calloc(function->instruction_count, sizeof(*function->instructions));
      if (function->instructions == NULL) {
        adam_internal_error("AIR lowering", "unable to allocate instructions");
        adam_air_destroy(air);
        return false;
      }
    }
    for (size_t j = 0; j < source->statement_count; j++) {
      const AdamStatement *statement = &source->statements[j];
      AdamAirInstruction *instruction = &function->instructions[j];
      instruction->location = statement->location;
      switch (statement->kind) {
      case ADAM_STATEMENT_DECLARATION:
        instruction->kind = ADAM_AIR_DECLARATION;
        instruction->as.declaration.destination =
            statement->as.declaration.local_index;
        if (statement->as.declaration.initializer != NULL) {
          instruction->as.declaration.initializer =
              lower_expression(statement->as.declaration.initializer);
          if (instruction->as.declaration.initializer == NULL) {
            adam_air_destroy(air);
            return false;
          }
        }
        break;
      case ADAM_STATEMENT_ASSIGNMENT:
        instruction->kind = ADAM_AIR_ASSIGNMENT;
        instruction->as.assignment.destination =
            statement->as.assignment.local_index;
        instruction->as.assignment.value =
            lower_expression(statement->as.assignment.value);
        if (instruction->as.assignment.value == NULL) {
          adam_air_destroy(air);
          return false;
        }
        break;
      case ADAM_STATEMENT_ARITHMETIC:
        instruction->kind = ADAM_AIR_ARITHMETIC;
        instruction->as.arithmetic.operation =
            statement->as.arithmetic.operation;
        instruction->as.arithmetic.destination =
            statement->as.arithmetic.local_index;
        instruction->as.arithmetic.source =
            lower_expression(statement->as.arithmetic.source);
        if (instruction->as.arithmetic.source == NULL) {
          adam_air_destroy(air);
          return false;
        }
        break;
      case ADAM_STATEMENT_RETURN:
        instruction->kind = ADAM_AIR_RETURN;
        instruction->as.return_value =
            lower_expression(statement->as.return_value);
        if (instruction->as.return_value == NULL) {
          adam_air_destroy(air);
          return false;
        }
        break;
      }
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
