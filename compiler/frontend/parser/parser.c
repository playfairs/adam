#include "adam/parser.h"

#include "adam/diagnostics.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  AdamSource *source;
  const AdamTokenArray *tokens;
  size_t index;
} Parser;

static AdamToken *peek(Parser *parser) {
  return &parser->tokens->items[parser->index];
}

static AdamToken *advance(Parser *parser) {
  AdamToken *token = peek(parser);
  if (token->kind != ADAM_TOKEN_EOF)
    parser->index++;
  return token;
}

static bool accept(Parser *parser, AdamTokenKind kind) {
  if (peek(parser)->kind != kind)
    return false;
  advance(parser);
  return true;
}

static bool expect(Parser *parser, AdamTokenKind kind,
                   const char *description) {
  if (accept(parser, kind))
    return true;
  adam_diagnostic(parser->source, peek(parser)->location, "syntax error",
                  "expected %s", description);
  return false;
}

static char *token_string(const AdamToken *token) {
  return adam_copy_string(token->text, token->length);
}

static bool append_item(void **items, size_t *count, size_t item_size,
                        const void *item) {
  if (*count == SIZE_MAX / item_size)
    return false;
  void *next = realloc(*items, (*count + 1) * item_size);
  if (next == NULL)
    return false;
  *items = next;
  memcpy((char *)next + *count * item_size, item, item_size);
  (*count)++;
  return true;
}

static void destroy_expression(AdamExpression *expression);

static AdamType parse_type(Parser *parser) {
  if (accept(parser, ADAM_TOKEN_I32))
    return ADAM_TYPE_I32;
  if (accept(parser, ADAM_TOKEN_I64))
    return ADAM_TYPE_I64;
  adam_diagnostic(parser->source, peek(parser)->location, "syntax error",
                  "expected type 'i32' or 'i64'");
  return ADAM_TYPE_INVALID;
}

static AdamExpression *parse_expression(Parser *parser) {
  bool negative = accept(parser, ADAM_TOKEN_MINUS);
  AdamToken *token = peek(parser);
  if (accept(parser, ADAM_TOKEN_INTEGER)) {
    AdamExpression *expression = calloc(1, sizeof(*expression));
    if (expression == NULL) {
      adam_internal_error("parser", "unable to allocate expression");
      return NULL;
    }
    expression->kind = ADAM_EXPR_INTEGER;
    expression->location =
        negative ? parser->tokens->items[parser->index - 2].location
                 : token->location;
    if (negative) {
      if (token->integer > UINT64_C(9223372036854775808)) {
        adam_diagnostic(parser->source, token->location, "syntax error",
                        "integer literal is outside the i64 range");
        free(expression);
        return NULL;
      }
      expression->as.integer = token->integer == UINT64_C(9223372036854775808)
                                   ? INT64_MIN
                                   : -(int64_t)token->integer;
    } else {
      if (token->integer > INT64_MAX) {
        adam_diagnostic(parser->source, token->location, "syntax error",
                        "positive integer literal is outside the i64 range");
        free(expression);
        return NULL;
      }
      expression->as.integer = (int64_t)token->integer;
    }
    return expression;
  }
  if (negative) {
    adam_diagnostic(parser->source, token->location, "syntax error",
                    "expected an integer after '-'");
    return NULL;
  }
  if (token->kind != ADAM_TOKEN_IDENTIFIER) {
    adam_diagnostic(parser->source, token->location, "syntax error",
                    "expected an integer, variable, or function call");
    return NULL;
  }
  advance(parser);
  AdamExpression *expression = calloc(1, sizeof(*expression));
  if (expression == NULL) {
    adam_internal_error("parser", "unable to allocate expression");
    return NULL;
  }
  expression->location = token->location;
  if (!accept(parser, ADAM_TOKEN_LPAREN)) {
    expression->kind = ADAM_EXPR_VARIABLE;
    expression->as.name = token_string(token);
    if (expression->as.name == NULL) {
      adam_internal_error("parser", "unable to allocate variable name");
      free(expression);
      return NULL;
    }
    return expression;
  }

  expression->kind = ADAM_EXPR_CALL;
  expression->as.call.name = token_string(token);
  if (expression->as.call.name == NULL) {
    adam_internal_error("parser", "unable to allocate function name");
    free(expression);
    return NULL;
  }
  if (peek(parser)->kind != ADAM_TOKEN_RPAREN) {
    do {
      AdamExpression *argument = parse_expression(parser);
      if (argument == NULL) {
        for (size_t i = 0; i < expression->as.call.argument_count; i++)
          destroy_expression(expression->as.call.arguments[i]);
        free(expression->as.call.arguments);
        free(expression->as.call.name);
        free(expression);
        return NULL;
      }
      if (!append_item((void **)&expression->as.call.arguments,
                       &expression->as.call.argument_count, sizeof(argument),
                       &argument)) {
        destroy_expression(argument);
        for (size_t i = 0; i < expression->as.call.argument_count; i++)
          destroy_expression(expression->as.call.arguments[i]);
        adam_internal_error("parser", "unable to append function argument");
        free(expression->as.call.name);
        free(expression->as.call.arguments);
        free(expression);
        return NULL;
      }
    } while (accept(parser, ADAM_TOKEN_COMMA));
  }
  if (!expect(parser, ADAM_TOKEN_RPAREN, "')'")) {
    for (size_t i = 0; i < expression->as.call.argument_count; i++)
      destroy_expression(expression->as.call.arguments[i]);
    free(expression->as.call.arguments);
    free(expression->as.call.name);
    free(expression);
    return NULL;
  }
  return expression;
}

static void destroy_expression(AdamExpression *expression) {
  if (expression == NULL)
    return;
  if (expression->kind == ADAM_EXPR_VARIABLE) {
    free(expression->as.name);
  } else if (expression->kind == ADAM_EXPR_CALL) {
    for (size_t i = 0; i < expression->as.call.argument_count; i++) {
      destroy_expression(expression->as.call.arguments[i]);
    }
    free(expression->as.call.arguments);
    free(expression->as.call.name);
  }
  free(expression);
}

static void destroy_statement(AdamStatement *statement) {
  switch (statement->kind) {
  case ADAM_STATEMENT_DECLARATION:
    free(statement->as.declaration.name);
    destroy_expression(statement->as.declaration.initializer);
    break;
  case ADAM_STATEMENT_ASSIGNMENT:
    free(statement->as.assignment.name);
    destroy_expression(statement->as.assignment.value);
    break;
  case ADAM_STATEMENT_ARITHMETIC:
    free(statement->as.arithmetic.destination);
    destroy_expression(statement->as.arithmetic.source);
    break;
  case ADAM_STATEMENT_RETURN:
    destroy_expression(statement->as.return_value);
    break;
  }
}

static bool parse_statement(Parser *parser, AdamStatement *statement) {
  AdamToken *token = peek(parser);
  statement->location = token->location;
  if (token->kind == ADAM_TOKEN_I32 || token->kind == ADAM_TOKEN_I64) {
    statement->kind = ADAM_STATEMENT_DECLARATION;
    statement->as.declaration.type = parse_type(parser);
    if (statement->as.declaration.type == ADAM_TYPE_INVALID)
      return false;
    token = peek(parser);
    if (!expect(parser, ADAM_TOKEN_IDENTIFIER, "a variable name"))
      return false;
    statement->as.declaration.name = token_string(token);
    statement->as.declaration.name_location = token->location;
    if (statement->as.declaration.name == NULL) {
      adam_internal_error("parser", "unable to allocate variable name");
      return false;
    }
    if (accept(parser, ADAM_TOKEN_EQUAL)) {
      statement->as.declaration.initializer = parse_expression(parser);
      if (statement->as.declaration.initializer == NULL)
        return false;
    }
    return expect(parser, ADAM_TOKEN_SEMICOLON, "';'");
  }
  if (accept(parser, ADAM_TOKEN_RET)) {
    statement->kind = ADAM_STATEMENT_RETURN;
    statement->as.return_value = parse_expression(parser);
    return statement->as.return_value != NULL &&
           expect(parser, ADAM_TOKEN_SEMICOLON, "';'");
  }
  if (token->kind != ADAM_TOKEN_IDENTIFIER) {
    adam_diagnostic(parser->source, token->location, "syntax error",
                    "expected a declaration, assignment, arithmetic "
                    "instruction, or return");
    return false;
  }
  advance(parser);
  if (accept(parser, ADAM_TOKEN_EQUAL)) {
    statement->kind = ADAM_STATEMENT_ASSIGNMENT;
    statement->as.assignment.name = token_string(token);
    statement->as.assignment.name_location = token->location;
    statement->as.assignment.value = parse_expression(parser);
    return statement->as.assignment.name != NULL &&
           statement->as.assignment.value != NULL &&
           expect(parser, ADAM_TOKEN_SEMICOLON, "';'");
  }
  AdamArithmeticKind operation;
  if (token->length == 3 && memcmp(token->text, "add", 3) == 0)
    operation = ADAM_ARITHMETIC_ADD;
  else if (token->length == 3 && memcmp(token->text, "sub", 3) == 0)
    operation = ADAM_ARITHMETIC_SUB;
  else if (token->length == 3 && memcmp(token->text, "mul", 3) == 0)
    operation = ADAM_ARITHMETIC_MUL;
  else if (token->length == 3 && memcmp(token->text, "div", 3) == 0)
    operation = ADAM_ARITHMETIC_DIV;
  else {
    adam_diagnostic(parser->source, token->location, "syntax error",
                    "expected an assignment or arithmetic instruction");
    return false;
  }
  statement->kind = ADAM_STATEMENT_ARITHMETIC;
  statement->as.arithmetic.operation = operation;
  AdamToken *destination = peek(parser);
  if (!expect(parser, ADAM_TOKEN_IDENTIFIER, "an arithmetic destination"))
    return false;
  statement->as.arithmetic.destination = token_string(destination);
  statement->as.arithmetic.destination_location = destination->location;
  if (statement->as.arithmetic.destination == NULL ||
      !expect(parser, ADAM_TOKEN_COMMA, "','"))
    return false;
  statement->as.arithmetic.source = parse_expression(parser);
  return statement->as.arithmetic.source != NULL &&
         expect(parser, ADAM_TOKEN_SEMICOLON, "';'");
}

static void destroy_function(AdamFunction *function) {
  free(function->name);
  for (size_t j = 0; j < function->parameter_count; j++)
    free(function->parameters[j].name);
  free(function->parameters);
  for (size_t j = 0; j < function->statement_count; j++)
    destroy_statement(&function->statements[j]);
  free(function->statements);
}

static bool parse_function(Parser *parser, AdamFunction *function) {
  if (!expect(parser, ADAM_TOKEN_FN, "'fn'"))
    return false;
  AdamToken *name = peek(parser);
  function->location = name->location;
  if (!expect(parser, ADAM_TOKEN_IDENTIFIER, "a function name"))
    return false;
  function->name = token_string(name);
  if (function->name == NULL || !expect(parser, ADAM_TOKEN_LPAREN, "'('"))
    return false;
  if (peek(parser)->kind != ADAM_TOKEN_RPAREN) {
    do {
      AdamParameter parameter = {0};
      parameter.location = peek(parser)->location;
      parameter.type = parse_type(parser);
      if (parameter.type == ADAM_TYPE_INVALID)
        return false;
      AdamToken *parameter_name = peek(parser);
      if (!expect(parser, ADAM_TOKEN_IDENTIFIER, "a parameter name"))
        return false;
      parameter.name = token_string(parameter_name);
      parameter.local_index = function->local_count++;
      if (parameter.name == NULL ||
          !append_item((void **)&function->parameters,
                       &function->parameter_count, sizeof(parameter),
                       &parameter)) {
        free(parameter.name);
        adam_internal_error("parser", "unable to append function parameter");
        return false;
      }
    } while (accept(parser, ADAM_TOKEN_COMMA));
  }
  if (!expect(parser, ADAM_TOKEN_RPAREN, "')'") ||
      !expect(parser, ADAM_TOKEN_ARROW, "'->'"))
    return false;
  function->return_type = parse_type(parser);
  if (function->return_type == ADAM_TYPE_INVALID ||
      !expect(parser, ADAM_TOKEN_LBRACE, "'{'"))
    return false;
  while (peek(parser)->kind != ADAM_TOKEN_RBRACE &&
         peek(parser)->kind != ADAM_TOKEN_EOF) {
    AdamStatement statement = {0};
    if (!parse_statement(parser, &statement)) {
      destroy_statement(&statement);
      return false;
    }
    if (statement.kind == ADAM_STATEMENT_DECLARATION)
      function->local_count++;
    if (!append_item((void **)&function->statements, &function->statement_count,
                     sizeof(statement), &statement)) {
      destroy_statement(&statement);
      adam_internal_error("parser", "unable to append function statement");
      return false;
    }
  }
  return expect(parser, ADAM_TOKEN_RBRACE, "'}'");
}

bool adam_parse(AdamSource *source, const AdamTokenArray *tokens,
                AdamProgram *program) {
  Parser parser = {source, tokens, 0};
  while (peek(&parser)->kind != ADAM_TOKEN_EOF) {
    AdamFunction function = {0};
    if (!parse_function(&parser, &function)) {
      destroy_function(&function);
      return false;
    }
    if (!append_item((void **)&program->functions, &program->function_count,
                     sizeof(function), &function)) {
      destroy_function(&function);
      adam_internal_error("parser", "unable to append function");
      return false;
    }
  }
  if (program->function_count == 0) {
    adam_diagnostic(source, peek(&parser)->location, "syntax error",
                    "expected at least one function");
    return false;
  }
  return true;
}

void adam_program_destroy(AdamProgram *program) {
  for (size_t i = 0; i < program->function_count; i++)
    destroy_function(&program->functions[i]);
  free(program->functions);
  program->functions = NULL;
  program->function_count = 0;
}
