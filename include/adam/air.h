#ifndef ADAM_AIR_H
#define ADAM_AIR_H

#include "adam/core.h"

typedef struct AdamProgram AdamProgram;

typedef enum {
  ADAM_AIR_INTEGER,
  ADAM_AIR_LOCAL,
  ADAM_AIR_CALL
} AdamAirExpressionKind;

typedef struct AdamAirExpression AdamAirExpression;

struct AdamAirExpression {
  AdamAirExpressionKind kind;
  AdamLocation location;
  AdamType type;
  union {
    int64_t integer;
    size_t local_index;
    struct {
      char *name;
      AdamAirExpression **arguments;
      size_t argument_count;
    } call;
  } as;
};

typedef enum {
  ADAM_AIR_DECLARATION,
  ADAM_AIR_ASSIGNMENT,
  ADAM_AIR_ARITHMETIC,
  ADAM_AIR_RETURN
} AdamAirInstructionKind;

typedef struct {
  AdamType type;
  size_t local_index;
} AdamAirParameter;

typedef struct {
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
    AdamAirExpression *return_value;
  } as;
} AdamAirInstruction;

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
