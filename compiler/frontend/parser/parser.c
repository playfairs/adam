#include "adam/parser.h"

#include "adam/diagnostics.h"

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
  AdamType type = ADAM_TYPE_INVALID;
  if (accept(parser, ADAM_TOKEN_I8))
    type = ADAM_TYPE_I8;
  else if (accept(parser, ADAM_TOKEN_I16))
    type = ADAM_TYPE_I16;
  else if (accept(parser, ADAM_TOKEN_I32))
    type = ADAM_TYPE_I32;
  else if (accept(parser, ADAM_TOKEN_I64))
    type = ADAM_TYPE_I64;
  else if (accept(parser, ADAM_TOKEN_U8))
    type = ADAM_TYPE_U8;
  else if (accept(parser, ADAM_TOKEN_U16))
    type = ADAM_TYPE_U16;
  else if (accept(parser, ADAM_TOKEN_U32))
    type = ADAM_TYPE_U32;
  else if (accept(parser, ADAM_TOKEN_U64))
    type = ADAM_TYPE_U64;
  else if (accept(parser, ADAM_TOKEN_BOOL))
    type = ADAM_TYPE_BOOL;
  else if (accept(parser, ADAM_TOKEN_VOID))
    type = ADAM_TYPE_VOID;

  if (type == ADAM_TYPE_INVALID) {
    adam_diagnostic(parser->source, peek(parser)->location, "syntax error",
                    "expected an integer type, 'bool', or 'void'");
    return type;
  }
  if (!accept(parser, ADAM_TOKEN_STAR))
    return type;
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
    adam_diagnostic(parser->source,
                    parser->tokens->items[parser->index - 1].location,
                    "syntax error", "void pointers are not supported");
    return ADAM_TYPE_INVALID;
  }
}

static bool is_type_token(AdamTokenKind kind) {
  return kind == ADAM_TOKEN_I8 || kind == ADAM_TOKEN_I16 ||
         kind == ADAM_TOKEN_I32 || kind == ADAM_TOKEN_I64 ||
         kind == ADAM_TOKEN_U8 || kind == ADAM_TOKEN_U16 ||
         kind == ADAM_TOKEN_U32 || kind == ADAM_TOKEN_U64 ||
         kind == ADAM_TOKEN_BOOL;
}

static AdamExpression *parse_expression(Parser *parser);

static AdamExpression *new_expression(AdamExpressionKind kind,
                                      AdamLocation location) {
  AdamExpression *expression = calloc(1, sizeof(*expression));
  if (expression == NULL) {
    adam_internal_error("parser", "unable to allocate expression");
    return NULL;
  }
  expression->kind = kind;
  expression->location = location;
  return expression;
}

static AdamExpression *parse_primary(Parser *parser) {
  AdamToken *token = peek(parser);
  if (accept(parser, ADAM_TOKEN_TRUE) || accept(parser, ADAM_TOKEN_FALSE)) {
    AdamExpression *expression =
        new_expression(ADAM_EXPR_BOOLEAN, token->location);
    if (expression != NULL)
      expression->as.boolean = token->kind == ADAM_TOKEN_TRUE;
    return expression;
  }
  if (accept(parser, ADAM_TOKEN_INTEGER)) {
    AdamExpression *expression =
        new_expression(ADAM_EXPR_INTEGER, token->location);
    if (expression != NULL)
      expression->as.integer = token->integer;
    return expression;
  }
  if (accept(parser, ADAM_TOKEN_LPAREN)) {
    AdamExpression *expression = parse_expression(parser);
    if (expression == NULL)
      return NULL;
    if (!expect(parser, ADAM_TOKEN_RPAREN, "')'")) {
      destroy_expression(expression);
      return NULL;
    }
    return expression;
  }
  if (token->kind != ADAM_TOKEN_IDENTIFIER) {
    adam_diagnostic(parser->source, token->location, "syntax error",
                    "expected an integer, variable, function call, or "
                    "parenthesized expression");
    return NULL;
  }
  advance(parser);
  AdamExpression *expression =
      new_expression(ADAM_EXPR_VARIABLE, token->location);
  if (expression == NULL)
    return NULL;
  expression->as.name = token_string(token);
  if (expression->as.name == NULL) {
    adam_internal_error("parser", "unable to allocate variable name");
    free(expression);
    return NULL;
  }
  if (!accept(parser, ADAM_TOKEN_LPAREN))
    return expression;

  expression->kind = ADAM_EXPR_CALL;
  expression->as.call.name = expression->as.name;
  if (peek(parser)->kind != ADAM_TOKEN_RPAREN) {
    do {
      AdamExpression *argument = parse_expression(parser);
      if (argument == NULL) {
        destroy_expression(expression);
        return NULL;
      }
      if (!append_item((void **)&expression->as.call.arguments,
                       &expression->as.call.argument_count, sizeof(argument),
                       &argument)) {
        destroy_expression(argument);
        destroy_expression(expression);
        adam_internal_error("parser", "unable to append function argument");
        return NULL;
      }
    } while (accept(parser, ADAM_TOKEN_COMMA));
  }
  if (!expect(parser, ADAM_TOKEN_RPAREN, "')'")) {
    destroy_expression(expression);
    return NULL;
  }
  return expression;
}

static AdamExpression *parse_unary(Parser *parser) {
  if (accept(parser, ADAM_TOKEN_AMPERSAND)) {
    AdamToken *operation = &parser->tokens->items[parser->index - 1];
    AdamToken *name = peek(parser);
    if (name->kind != ADAM_TOKEN_IDENTIFIER) {
      adam_diagnostic(parser->source, name->location, "syntax error",
                      "address-of requires a local variable");
      return NULL;
    }
    advance(parser);
    AdamExpression *variable =
        new_expression(ADAM_EXPR_VARIABLE, name->location);
    if (variable == NULL)
      return NULL;
    variable->as.name = token_string(name);
    if (variable->as.name == NULL) {
      free(variable);
      adam_internal_error("parser", "unable to allocate variable name");
      return NULL;
    }
    AdamExpression *expression =
        new_expression(ADAM_EXPR_ADDRESS_OF, operation->location);
    if (expression == NULL) {
      destroy_expression(variable);
      return NULL;
    }
    expression->as.operand = variable;
    return expression;
  }
  if (accept(parser, ADAM_TOKEN_STAR)) {
    AdamToken *operation = &parser->tokens->items[parser->index - 1];
    AdamExpression *operand = parse_unary(parser);
    if (operand == NULL)
      return NULL;
    AdamExpression *expression =
        new_expression(ADAM_EXPR_DEREFERENCE, operation->location);
    if (expression == NULL) {
      destroy_expression(operand);
      return NULL;
    }
    expression->as.operand = operand;
    return expression;
  }
  if (accept(parser, ADAM_TOKEN_BANG)) {
    AdamToken *operation = &parser->tokens->items[parser->index - 1];
    AdamExpression *operand = parse_unary(parser);
    if (operand == NULL)
      return NULL;
    AdamExpression *expression =
        new_expression(ADAM_EXPR_NOT, operation->location);
    if (expression == NULL) {
      destroy_expression(operand);
      return NULL;
    }
    expression->as.operand = operand;
    return expression;
  }
  if (peek(parser)->kind != ADAM_TOKEN_MINUS)
    return parse_primary(parser);

  AdamToken *minus = advance(parser);
  if (peek(parser)->kind == ADAM_TOKEN_INTEGER) {
    AdamToken *token = advance(parser);
    AdamExpression *expression =
        new_expression(ADAM_EXPR_INTEGER, minus->location);
    if (expression != NULL) {
      expression->as.integer = token->integer;
      expression->integer_negative = true;
    }
    return expression;
  }

  AdamExpression *operand = parse_unary(parser);
  if (operand == NULL)
    return NULL;
  AdamExpression *expression =
      new_expression(ADAM_EXPR_NEGATE, minus->location);
  if (expression == NULL) {
    destroy_expression(operand);
    return NULL;
  }
  expression->as.operand = operand;
  return expression;
}

static AdamExpression *make_binary(AdamExpression *left,
                                   AdamBinaryOperator operation,
                                   AdamExpression *right,
                                   AdamLocation location) {
  if (right == NULL) {
    destroy_expression(left);
    return NULL;
  }
  AdamExpression *expression = new_expression(ADAM_EXPR_BINARY, location);
  if (expression == NULL) {
    destroy_expression(left);
    destroy_expression(right);
    return NULL;
  }
  expression->as.binary.operation = operation;
  expression->as.binary.left = left;
  expression->as.binary.right = right;
  return expression;
}

static AdamExpression *parse_multiplicative(Parser *parser) {
  AdamExpression *expression = parse_unary(parser);
  if (expression == NULL)
    return NULL;
  while (peek(parser)->kind == ADAM_TOKEN_STAR ||
         peek(parser)->kind == ADAM_TOKEN_SLASH) {
    AdamToken *operation = advance(parser);
    AdamBinaryOperator kind =
        operation->kind == ADAM_TOKEN_STAR ? ADAM_BINARY_MUL : ADAM_BINARY_DIV;
    expression =
        make_binary(expression, kind, parse_unary(parser), operation->location);
    if (expression == NULL)
      return NULL;
  }
  return expression;
}

static AdamExpression *parse_additive(Parser *parser) {
  AdamExpression *expression = parse_multiplicative(parser);
  if (expression == NULL)
    return NULL;
  while (peek(parser)->kind == ADAM_TOKEN_PLUS ||
         peek(parser)->kind == ADAM_TOKEN_MINUS) {
    AdamToken *operation = advance(parser);
    AdamBinaryOperator kind =
        operation->kind == ADAM_TOKEN_PLUS ? ADAM_BINARY_ADD : ADAM_BINARY_SUB;
    expression = make_binary(expression, kind, parse_multiplicative(parser),
                             operation->location);
    if (expression == NULL)
      return NULL;
  }
  return expression;
}

static AdamExpression *parse_relational(Parser *parser) {
  AdamExpression *expression = parse_additive(parser);
  if (expression == NULL)
    return NULL;
  while (peek(parser)->kind == ADAM_TOKEN_LESS ||
         peek(parser)->kind == ADAM_TOKEN_LESS_EQUAL ||
         peek(parser)->kind == ADAM_TOKEN_GREATER ||
         peek(parser)->kind == ADAM_TOKEN_GREATER_EQUAL) {
    AdamToken *operation = advance(parser);
    AdamBinaryOperator kind =
        operation->kind == ADAM_TOKEN_LESS         ? ADAM_BINARY_LESS
        : operation->kind == ADAM_TOKEN_LESS_EQUAL ? ADAM_BINARY_LESS_EQUAL
        : operation->kind == ADAM_TOKEN_GREATER    ? ADAM_BINARY_GREATER
                                                   : ADAM_BINARY_GREATER_EQUAL;
    expression = make_binary(expression, kind, parse_additive(parser),
                             operation->location);
    if (expression == NULL)
      return NULL;
  }
  return expression;
}

static AdamExpression *parse_equality(Parser *parser) {
  AdamExpression *expression = parse_relational(parser);
  if (expression == NULL)
    return NULL;
  while (peek(parser)->kind == ADAM_TOKEN_EQUAL_EQUAL ||
         peek(parser)->kind == ADAM_TOKEN_BANG_EQUAL) {
    AdamToken *operation = advance(parser);
    AdamBinaryOperator kind = operation->kind == ADAM_TOKEN_EQUAL_EQUAL
                                  ? ADAM_BINARY_EQUAL
                                  : ADAM_BINARY_NOT_EQUAL;
    expression = make_binary(expression, kind, parse_relational(parser),
                             operation->location);
    if (expression == NULL)
      return NULL;
  }
  return expression;
}

static AdamExpression *parse_logical_and(Parser *parser) {
  AdamExpression *expression = parse_equality(parser);
  if (expression == NULL)
    return NULL;
  while (peek(parser)->kind == ADAM_TOKEN_AND_AND) {
    AdamToken *operation = advance(parser);
    expression = make_binary(expression, ADAM_BINARY_AND,
                             parse_equality(parser), operation->location);
    if (expression == NULL)
      return NULL;
  }
  return expression;
}

static AdamExpression *parse_expression(Parser *parser) {
  AdamExpression *expression = parse_logical_and(parser);
  if (expression == NULL)
    return NULL;
  while (peek(parser)->kind == ADAM_TOKEN_OR_OR) {
    AdamToken *operation = advance(parser);
    expression = make_binary(expression, ADAM_BINARY_OR,
                             parse_logical_and(parser), operation->location);
    if (expression == NULL)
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
  } else if (expression->kind == ADAM_EXPR_BINARY) {
    destroy_expression(expression->as.binary.left);
    destroy_expression(expression->as.binary.right);
  } else if (expression->kind == ADAM_EXPR_NEGATE) {
    destroy_expression(expression->as.operand);
  } else if (expression->kind == ADAM_EXPR_NOT) {
    destroy_expression(expression->as.operand);
  } else if (expression->kind == ADAM_EXPR_ADDRESS_OF ||
             expression->kind == ADAM_EXPR_DEREFERENCE) {
    destroy_expression(expression->as.operand);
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
  case ADAM_STATEMENT_CALL:
    destroy_expression(statement->as.call);
    break;
  case ADAM_STATEMENT_DEREFERENCE_ASSIGNMENT:
    destroy_expression(statement->as.dereference_assignment.pointer);
    destroy_expression(statement->as.dereference_assignment.value);
    break;
  case ADAM_STATEMENT_RETURN:
    destroy_expression(statement->as.return_value);
    break;
  case ADAM_STATEMENT_IF:
    destroy_expression(statement->as.conditional.condition);
    for (size_t i = 0; i < statement->as.conditional.then_count; i++)
      destroy_statement(&statement->as.conditional.then_statements[i]);
    for (size_t i = 0; i < statement->as.conditional.else_count; i++)
      destroy_statement(&statement->as.conditional.else_statements[i]);
    free(statement->as.conditional.then_statements);
    free(statement->as.conditional.else_statements);
    break;
  case ADAM_STATEMENT_WHILE:
    destroy_expression(statement->as.loop.condition);
    for (size_t i = 0; i < statement->as.loop.statement_count; i++)
      destroy_statement(&statement->as.loop.statements[i]);
    free(statement->as.loop.statements);
    break;
  case ADAM_STATEMENT_BREAK:
  case ADAM_STATEMENT_CONTINUE:
    break;
  }
}

static bool parse_statement(Parser *parser, AdamFunction *function,
                            size_t scope_id, AdamStatement *statement);

static bool parse_block(Parser *parser, AdamFunction *function, size_t scope_id,
                        AdamStatement **statements, size_t *statement_count) {
  if (!expect(parser, ADAM_TOKEN_LBRACE, "'{'"))
    return false;
  while (peek(parser)->kind != ADAM_TOKEN_RBRACE &&
         peek(parser)->kind != ADAM_TOKEN_EOF) {
    AdamStatement statement = {0};
    if (!parse_statement(parser, function, scope_id, &statement)) {
      destroy_statement(&statement);
      return false;
    }
    if (!append_item((void **)statements, statement_count, sizeof(statement),
                     &statement)) {
      destroy_statement(&statement);
      adam_internal_error("parser", "unable to append block statement");
      return false;
    }
  }
  return expect(parser, ADAM_TOKEN_RBRACE, "'}'");
}

static bool parse_statement(Parser *parser, AdamFunction *function,
                            size_t scope_id, AdamStatement *statement) {
  AdamToken *token = peek(parser);
  statement->location = token->location;
  if (accept(parser, ADAM_TOKEN_LET)) {
    statement->kind = ADAM_STATEMENT_DECLARATION;
    statement->as.declaration.mutable = accept(parser, ADAM_TOKEN_MUT);
    token = peek(parser);
    if (!expect(parser, ADAM_TOKEN_IDENTIFIER, "a binding name"))
      return false;
    statement->as.declaration.name = token_string(token);
    statement->as.declaration.name_location = token->location;
    statement->as.declaration.type = ADAM_TYPE_INVALID;
    statement->as.declaration.local_index = function->local_count++;
    statement->as.declaration.scope_id = scope_id;
    if (statement->as.declaration.name == NULL) {
      adam_internal_error("parser", "unable to allocate binding name");
      return false;
    }
    if (accept(parser, ADAM_TOKEN_COLON)) {
      statement->as.declaration.type = parse_type(parser);
      if (statement->as.declaration.type == ADAM_TYPE_INVALID)
        return false;
    }
    if (accept(parser, ADAM_TOKEN_EQUAL)) {
      statement->as.declaration.initializer = parse_expression(parser);
      if (statement->as.declaration.initializer == NULL)
        return false;
    } else if (statement->as.declaration.type == ADAM_TYPE_INVALID) {
      adam_diagnostic(parser->source, token->location, "syntax error",
                      "a binding without a type annotation requires an "
                      "initializer");
      return false;
    }
    return expect(parser, ADAM_TOKEN_SEMICOLON, "';'");
  }
  if (is_type_token(token->kind)) {
    statement->kind = ADAM_STATEMENT_DECLARATION;
    statement->as.declaration.type = parse_type(parser);
    statement->as.declaration.mutable = true;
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
    statement->as.declaration.local_index = function->local_count++;
    statement->as.declaration.scope_id = scope_id;
    if (accept(parser, ADAM_TOKEN_EQUAL)) {
      statement->as.declaration.initializer = parse_expression(parser);
      if (statement->as.declaration.initializer == NULL)
        return false;
    }
    return expect(parser, ADAM_TOKEN_SEMICOLON, "';'");
  }
  if (accept(parser, ADAM_TOKEN_STAR)) {
    parser->index--;
    AdamExpression *target = parse_unary(parser);
    if (target == NULL)
      return false;
    if (target->kind != ADAM_EXPR_DEREFERENCE) {
      destroy_expression(target);
      adam_diagnostic(parser->source, token->location, "syntax error",
                      "expected a dereference assignment");
      return false;
    }
    statement->kind = ADAM_STATEMENT_DEREFERENCE_ASSIGNMENT;
    statement->as.dereference_assignment.pointer = target->as.operand;
    target->as.operand = NULL;
    free(target);
    if (!expect(parser, ADAM_TOKEN_EQUAL, "'='"))
      return false;
    statement->as.dereference_assignment.value = parse_expression(parser);
    return statement->as.dereference_assignment.value != NULL &&
           expect(parser, ADAM_TOKEN_SEMICOLON, "';'");
  }
  if (accept(parser, ADAM_TOKEN_IF)) {
    statement->kind = ADAM_STATEMENT_IF;
    if (!expect(parser, ADAM_TOKEN_LPAREN, "'('"))
      return false;
    statement->as.conditional.condition = parse_expression(parser);
    if (statement->as.conditional.condition == NULL ||
        !expect(parser, ADAM_TOKEN_RPAREN, "')'"))
      return false;
    size_t then_scope = function->next_scope_id++;
    if (!parse_block(parser, function, then_scope,
                     &statement->as.conditional.then_statements,
                     &statement->as.conditional.then_count))
      return false;
    if (accept(parser, ADAM_TOKEN_ELSE)) {
      size_t else_scope = function->next_scope_id++;
      if (!parse_block(parser, function, else_scope,
                       &statement->as.conditional.else_statements,
                       &statement->as.conditional.else_count))
        return false;
    }
    return true;
  }
  if (accept(parser, ADAM_TOKEN_WHILE)) {
    statement->kind = ADAM_STATEMENT_WHILE;
    if (!expect(parser, ADAM_TOKEN_LPAREN, "'('"))
      return false;
    statement->as.loop.condition = parse_expression(parser);
    if (statement->as.loop.condition == NULL ||
        !expect(parser, ADAM_TOKEN_RPAREN, "')'"))
      return false;
    size_t body_scope = function->next_scope_id++;
    return parse_block(parser, function, body_scope,
                       &statement->as.loop.statements,
                       &statement->as.loop.statement_count);
  }
  if (accept(parser, ADAM_TOKEN_BREAK)) {
    statement->kind = ADAM_STATEMENT_BREAK;
    return expect(parser, ADAM_TOKEN_SEMICOLON, "';'");
  }
  if (accept(parser, ADAM_TOKEN_CONTINUE)) {
    statement->kind = ADAM_STATEMENT_CONTINUE;
    return expect(parser, ADAM_TOKEN_SEMICOLON, "';'");
  }
  if (accept(parser, ADAM_TOKEN_RET)) {
    statement->kind = ADAM_STATEMENT_RETURN;
    if (accept(parser, ADAM_TOKEN_SEMICOLON))
      return true;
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
  size_t identifier_index = parser->index;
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
  AdamArithmeticKind compound_operation;
  bool compound_assignment = true;
  switch (peek(parser)->kind) {
  case ADAM_TOKEN_PLUS_EQUAL:
    compound_operation = ADAM_ARITHMETIC_ADD;
    break;
  case ADAM_TOKEN_MINUS_EQUAL:
    compound_operation = ADAM_ARITHMETIC_SUB;
    break;
  case ADAM_TOKEN_STAR_EQUAL:
    compound_operation = ADAM_ARITHMETIC_MUL;
    break;
  case ADAM_TOKEN_SLASH_EQUAL:
    compound_operation = ADAM_ARITHMETIC_DIV;
    break;
  default:
    compound_assignment = false;
    compound_operation = ADAM_ARITHMETIC_ADD;
    break;
  }
  if (compound_assignment) {
    advance(parser);
    statement->kind = ADAM_STATEMENT_ARITHMETIC;
    statement->as.arithmetic.operation = compound_operation;
    statement->as.arithmetic.destination = token_string(token);
    statement->as.arithmetic.destination_location = token->location;
    statement->as.arithmetic.source = parse_expression(parser);
    return statement->as.arithmetic.destination != NULL &&
           statement->as.arithmetic.source != NULL &&
           expect(parser, ADAM_TOKEN_SEMICOLON, "';'");
  }
  if (peek(parser)->kind == ADAM_TOKEN_LPAREN) {
    parser->index = identifier_index;
    statement->kind = ADAM_STATEMENT_CALL;
    statement->as.call = parse_expression(parser);
    if (statement->as.call == NULL)
      return false;
    if (statement->as.call->kind != ADAM_EXPR_CALL) {
      adam_diagnostic(parser->source, statement->location, "syntax error",
                      "only function calls can be used as statements");
      return false;
    }
    return expect(parser, ADAM_TOKEN_SEMICOLON, "';'");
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
      AdamToken *parameter_name = peek(parser);
      if (parameter_name->kind == ADAM_TOKEN_IDENTIFIER ||
          parameter_name->kind == ADAM_TOKEN_MUT) {
        parameter.mutable = accept(parser, ADAM_TOKEN_MUT);
        parameter_name = peek(parser);
        parameter.location = parameter_name->location;
        if (!expect(parser, ADAM_TOKEN_IDENTIFIER, "a parameter name"))
          return false;
        if (!expect(parser, ADAM_TOKEN_COLON, "':' after a parameter name"))
          return false;
        parameter.type = parse_type(parser);
        if (parameter.type == ADAM_TYPE_INVALID)
          return false;
      } else {
        parameter.location = parameter_name->location;
        parameter.type = parse_type(parser);
        if (parameter.type == ADAM_TYPE_INVALID)
          return false;
        parameter_name = peek(parser);
        if (!expect(parser, ADAM_TOKEN_IDENTIFIER, "a parameter name"))
          return false;
        parameter.mutable = true;
      }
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
  if (function->return_type == ADAM_TYPE_INVALID)
    return false;
  function->next_scope_id = 1;
  return parse_block(parser, function, 0, &function->statements,
                     &function->statement_count);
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
