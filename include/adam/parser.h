#ifndef ADAM_PARSER_H
#define ADAM_PARSER_H

#include "adam/lexer.h"

typedef enum {
  ADAM_EXPR_INTEGER,
  ADAM_EXPR_VARIABLE,
  ADAM_EXPR_CALL
} AdamExpressionKind;

typedef struct AdamExpression AdamExpression;

struct AdamExpression {
  AdamExpressionKind kind;
  AdamLocation location;
  AdamType type;
  size_t local_index;
  union {
    int64_t integer;
    char *name;
    struct {
      char *name;
      AdamExpression **arguments;
      size_t argument_count;
    } call;
  } as;
};

typedef enum {
  ADAM_STATEMENT_DECLARATION,
  ADAM_STATEMENT_ASSIGNMENT,
  ADAM_STATEMENT_ARITHMETIC,
  ADAM_STATEMENT_RETURN
} AdamStatementKind;

typedef struct {
  AdamStatementKind kind;
  AdamLocation location;
  union {
    struct {
      AdamType type;
      char *name;
      AdamLocation name_location;
      AdamExpression *initializer;
      size_t local_index;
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
    AdamExpression *return_value;
  } as;
} AdamStatement;

typedef struct {
  AdamType type;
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
} AdamFunction;

typedef struct AdamProgram {
  AdamFunction *functions;
  size_t function_count;
} AdamProgram;

bool adam_parse(AdamSource *source, const AdamTokenArray *tokens,
                AdamProgram *program);
void adam_program_destroy(AdamProgram *program);

#endif
