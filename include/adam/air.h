#ifndef ADAM_AIR_H
#define ADAM_AIR_H

#include "adam/core.h"

typedef struct AdamProgram AdamProgram;

typedef enum {
  ADAM_AIR_INTEGER,
  ADAM_AIR_BOOLEAN,
  ADAM_AIR_LOCAL,
  ADAM_AIR_CALL,
  ADAM_AIR_BINARY,
  ADAM_AIR_NEGATE,
  ADAM_AIR_NOT,
  ADAM_AIR_ADDRESS_OF,
  ADAM_AIR_DEREFERENCE
} AdamAirExpressionKind;

typedef struct AdamAirExpression AdamAirExpression;

struct AdamAirExpression {
  AdamAirExpressionKind kind;
  AdamLocation location;
  AdamType type;
  bool integer_negative;
  union {
    uint64_t integer;
    bool boolean;
    size_t local_index;
    struct {
      char *name;
      AdamAirExpression **arguments;
      size_t argument_count;
    } call;
    struct {
      AdamBinaryOperator operation;
      AdamAirExpression *left;
      AdamAirExpression *right;
    } binary;
    AdamAirExpression *operand;
  } as;
};

typedef enum {
  ADAM_AIR_DECLARATION,
  ADAM_AIR_ASSIGNMENT,
  ADAM_AIR_ARITHMETIC,
  ADAM_AIR_CALL_STATEMENT,
  ADAM_AIR_DEREFERENCE_ASSIGNMENT,
  ADAM_AIR_RETURN,
  ADAM_AIR_IF,
  ADAM_AIR_WHILE,
  ADAM_AIR_BREAK,
  ADAM_AIR_CONTINUE
} AdamAirInstructionKind;

typedef struct AdamAirInstruction AdamAirInstruction;

typedef struct {
  AdamType type;
  size_t local_index;
} AdamAirParameter;

struct AdamAirInstruction {
  AdamAirInstructionKind kind;
  AdamLocation location;
  union {
    struct {
      size_t destination;
      AdamAirExpression *initializer;
    } declaration;
    struct {
      size_t destination;
      AdamAirExpression *value;
    } assignment;
    struct {
      AdamArithmeticKind operation;
      size_t destination;
      AdamAirExpression *source;
    } arithmetic;
    AdamAirExpression *call;
    struct {
      AdamAirExpression *pointer;
      AdamAirExpression *value;
      AdamType type;
    } dereference_assignment;
    AdamAirExpression *return_value;
    struct {
      AdamAirExpression *condition;
      AdamAirInstruction *then_instructions;
      size_t then_count;
      AdamAirInstruction *else_instructions;
      size_t else_count;
    } conditional;
    struct {
      AdamAirExpression *condition;
      AdamAirInstruction *instructions;
      size_t instruction_count;
    } loop;
  } as;
};

typedef struct {
  char *name;
  AdamType return_type;
  AdamAirParameter *parameters;
  size_t parameter_count;
  AdamType *local_types;
  size_t local_count;
  AdamAirInstruction *instructions;
  size_t instruction_count;
} AdamAirFunction;

typedef struct {
  AdamAirFunction *functions;
  size_t function_count;
} AdamAirProgram;

bool adam_lower_to_air(const AdamProgram *program, AdamAirProgram *air);
void adam_air_destroy(AdamAirProgram *air);

#endif
