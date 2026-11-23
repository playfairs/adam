#ifndef ADAM_PARSER_H
#define ADAM_PARSER_H

#include "adam/lexer.h"

typedef enum {
  ADAM_EXPR_INTEGER,
  ADAM_EXPR_VARIABLE,
  ADAM_EXPR_CALL,
  ADAM_EXPR_BINARY,
  ADAM_EXPR_NEGATE,
  ADAM_EXPR_BOOLEAN,
  ADAM_EXPR_NOT,
  ADAM_EXPR_ADDRESS_OF,
  ADAM_EXPR_DEREFERENCE
} AdamExpressionKind;

typedef struct AdamExpression AdamExpression;

struct AdamExpression {
  AdamExpressionKind kind;
  AdamLocation location;
  AdamType type;
  size_t local_index;
  bool integer_negative;
  union {
    uint64_t integer;
    char *name;
    struct {
      char *name;
      AdamExpression **arguments;
      size_t argument_count;
    } call;
    struct {
      AdamBinaryOperator operation;
      AdamExpression *left;
      AdamExpression *right;
    } binary;
    AdamExpression *operand;
    bool boolean;
  } as;
};

typedef enum {
  ADAM_STATEMENT_DECLARATION,
  ADAM_STATEMENT_ASSIGNMENT,
  ADAM_STATEMENT_ARITHMETIC,
  ADAM_STATEMENT_CALL,
  ADAM_STATEMENT_DEREFERENCE_ASSIGNMENT,
  ADAM_STATEMENT_RETURN,
  ADAM_STATEMENT_IF,
  ADAM_STATEMENT_WHILE,
  ADAM_STATEMENT_BREAK,
  ADAM_STATEMENT_CONTINUE
} AdamStatementKind;

typedef struct AdamStatement AdamStatement;

struct AdamStatement {
  AdamStatementKind kind;
  AdamLocation location;
  union {
    struct {
      AdamType type;
      bool mutable;
      char *name;
      AdamLocation name_location;
      AdamExpression *initializer;
      size_t local_index;
      size_t scope_id;
    } declaration;
    struct {
      char *name;
      AdamLocation name_location;
      AdamExpression *value;
      size_t local_index;
    } assignment;
    struct {
      AdamArithmeticKind operation;
      char *destination;
      AdamLocation destination_location;
      size_t local_index;
      AdamExpression *source;
    } arithmetic;
    AdamExpression *call;
    struct {
      AdamExpression *pointer;
      AdamExpression *value;
    } dereference_assignment;
    AdamExpression *return_value;
    struct {
      AdamExpression *condition;
      AdamStatement *then_statements;
      size_t then_count;
      AdamStatement *else_statements;
      size_t else_count;
    } conditional;
    struct {
      AdamExpression *condition;
      AdamStatement *statements;
      size_t statement_count;
    } loop;
  } as;
};

typedef struct {
  AdamType type;
  bool mutable;
  char *name;
  AdamLocation location;
  size_t local_index;
} AdamParameter;

typedef struct {
  char *name;
  AdamLocation location;
  AdamParameter *parameters;
  size_t parameter_count;
  AdamType return_type;
  AdamStatement *statements;
  size_t statement_count;
  size_t local_count;
  size_t next_scope_id;
} AdamFunction;

typedef struct AdamProgram {
  AdamFunction *functions;
  size_t function_count;
} AdamProgram;

bool adam_parse(AdamSource *source, const AdamTokenArray *tokens,
                AdamProgram *program);
void adam_program_destroy(AdamProgram *program);

#endif
