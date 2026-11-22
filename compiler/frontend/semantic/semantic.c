#include "adam/semantic.h"

#include "adam/diagnostics.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  const char *name;
  AdamType type;
  bool initialized;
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
  for (size_t i = 0; i < count; i++) {
    if (locals[i].name != NULL && same_name(locals[i].name, name)) {
      if (index != NULL)
        *index = i;
      return &locals[i];
    }
  }
  return NULL;
}

static AdamType analyze_expression(AdamSource *source, AdamProgram *program,
                                   Local *locals, size_t local_count,
                                   AdamExpression *expression) {
  if (expression == NULL)
    return ADAM_TYPE_INVALID;
  if (expression->kind == ADAM_EXPR_INTEGER) {
    expression->type = ADAM_TYPE_I64;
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
    AdamType argument_type = analyze_expression(
        source, program, locals, local_count, expression->as.call.arguments[i]);
    AdamExpression *argument = expression->as.call.arguments[i];
    bool literal_fits_i32 = argument->kind == ADAM_EXPR_INTEGER &&
                            argument->as.integer >= INT32_MIN &&
                            argument->as.integer <= INT32_MAX;
    if (i < count && argument_type != ADAM_TYPE_INVALID &&
        argument_type != callee->parameters[i].type &&
        !(callee->parameters[i].type == ADAM_TYPE_I32 && literal_fits_i32)) {
      adam_diagnostic(
          source, expression->as.call.arguments[i]->location, "type error",
          "argument %zu of '%s' has type %s; expected %s", i + 1, callee->name,
          argument_type == ADAM_TYPE_I32 ? "i32" : "i64",
          callee->parameters[i].type == ADAM_TYPE_I32 ? "i32" : "i64");
      valid = false;
    } else if (i < count && callee->parameters[i].type == ADAM_TYPE_I32 &&
               literal_fits_i32) {
      argument->type = ADAM_TYPE_I32;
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
                  description, actual == ADAM_TYPE_I32 ? "i32" : "i64",
                  expected == ADAM_TYPE_I32 ? "i32" : "i64");
  return false;
}

static bool check_expression_type(AdamSource *source,
                                  AdamExpression *expression, AdamType actual,
                                  AdamType expected, const char *description) {
  if (expression->kind == ADAM_EXPR_INTEGER && expected == ADAM_TYPE_I32 &&
      expression->as.integer >= INT32_MIN &&
      expression->as.integer <= INT32_MAX) {
    expression->type = ADAM_TYPE_I32;
    return true;
  }
  return check_type(source, expression->location, actual, expected,
                    description);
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
    for (size_t j = 0; j < i; j++) {
      if (same_name(parameter->name, function->parameters[j].name)) {
        adam_diagnostic(source, parameter->location, "semantic error",
                        "duplicate declaration of '%s'", parameter->name);
        valid = false;
      }
    }
    locals[parameter->local_index] =
        (Local){parameter->name, parameter->type, true};
  }
  for (size_t i = 0; i < function->statement_count; i++) {
    AdamStatement *statement = &function->statements[i];
    if (statement->kind == ADAM_STATEMENT_DECLARATION) {
      size_t index = 0;
      if (find_local(locals, function->local_count,
                     statement->as.declaration.name, &index) != NULL) {
        adam_diagnostic(source, statement->as.declaration.name_location,
                        "semantic error", "duplicate declaration of '%s'",
                        statement->as.declaration.name);
        valid = false;
        continue;
      }
      index = function->parameter_count;
      for (size_t j = 0; j < i; j++) {
        if (function->statements[j].kind == ADAM_STATEMENT_DECLARATION)
          index++;
      }
      statement->as.declaration.local_index = index;
      Local *local = &locals[index];
      *local = (Local){statement->as.declaration.name,
                       statement->as.declaration.type, false};
      if (statement->as.declaration.initializer != NULL) {
        AdamType value_type =
            analyze_expression(source, program, locals, function->local_count,
                               statement->as.declaration.initializer);
        if (check_expression_type(source, statement->as.declaration.initializer,
                                  value_type, local->type, "initializer"))
          local->initialized = true;
        else
          valid = false;
      }
    } else if (statement->kind == ADAM_STATEMENT_ASSIGNMENT) {
      size_t index = 0;
      Local *local = find_local(locals, function->local_count,
                                statement->as.assignment.name, &index);
      if (local == NULL) {
        adam_diagnostic(source, statement->location, "semantic error",
                        "unknown variable '%s'", statement->as.assignment.name);
        valid = false;
        continue;
      }
      statement->as.assignment.local_index = index;
      AdamType value_type =
          analyze_expression(source, program, locals, function->local_count,
                             statement->as.assignment.value);
      if (check_expression_type(source, statement->as.assignment.value,
                                value_type, local->type, "assignment"))
        local->initialized = true;
      else
        valid = false;
    } else if (statement->kind == ADAM_STATEMENT_ARITHMETIC) {
      size_t index = 0;
      Local *local = find_local(locals, function->local_count,
                                statement->as.arithmetic.destination, &index);
      if (local == NULL) {
        adam_diagnostic(source, statement->as.assignment.name_location,
                        "semantic error", "unknown variable '%s'",
                        statement->as.arithmetic.destination);
        valid = false;
        continue;
      }
      statement->as.arithmetic.local_index = index;
      if (!local->initialized) {
        adam_diagnostic(source, statement->as.arithmetic.destination_location,
                        "semantic error",
                        "variable '%s' may be used before it is initialized",
                        statement->as.arithmetic.destination);
        valid = false;
      }
      AdamType source_type =
          analyze_expression(source, program, locals, function->local_count,
                             statement->as.arithmetic.source);
      if (!check_expression_type(source, statement->as.arithmetic.source,
                                 source_type, local->type,
                                 "arithmetic operand"))
        valid = false;
      if (statement->as.arithmetic.operation == ADAM_ARITHMETIC_DIV &&
          statement->as.arithmetic.source->kind == ADAM_EXPR_INTEGER &&
          statement->as.arithmetic.source->as.integer == 0) {
        adam_diagnostic(source, statement->as.arithmetic.source->location,
                        "semantic error", "division by constant zero");
        valid = false;
      }
    } else {
      AdamType return_type =
          analyze_expression(source, program, locals, function->local_count,
                             statement->as.return_value);
      if (!check_expression_type(source, statement->as.return_value,
                                 return_type, function->return_type,
                                 "return value"))
        valid = false;
      if (i + 1 != function->statement_count) {
        adam_diagnostic(source, statement->as.arithmetic.destination_location,
                        "semantic error",
                        "return must be the final statement in a function");
        valid = false;
      }
    }
  }
  if (function->statement_count == 0 ||
      function->statements[function->statement_count - 1].kind !=
          ADAM_STATEMENT_RETURN) {
    AdamLocation location = function->location;
    adam_diagnostic(source, location, "semantic error",
                    "function '%s' must end with a return statement",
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
