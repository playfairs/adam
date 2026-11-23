#ifndef ADAM_CORE_H
#define ADAM_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
  size_t offset;
  unsigned line;
  unsigned column;
} AdamLocation;

typedef struct {
  const char *filename;
  const char *text;
  size_t length;
  bool has_error;
} AdamSource;

typedef enum {
  ADAM_TYPE_INVALID,
  ADAM_TYPE_I8,
  ADAM_TYPE_I16,
  ADAM_TYPE_I32,
  ADAM_TYPE_I64,
  ADAM_TYPE_U8,
  ADAM_TYPE_U16,
  ADAM_TYPE_U32,
  ADAM_TYPE_U64,
  ADAM_TYPE_BOOL,
  ADAM_TYPE_VOID,
  ADAM_TYPE_I8_POINTER,
  ADAM_TYPE_I16_POINTER,
  ADAM_TYPE_I32_POINTER,
  ADAM_TYPE_I64_POINTER,
  ADAM_TYPE_U8_POINTER,
  ADAM_TYPE_U16_POINTER,
  ADAM_TYPE_U32_POINTER,
  ADAM_TYPE_U64_POINTER,
  ADAM_TYPE_BOOL_POINTER
} AdamType;

typedef enum {
  ADAM_ARITHMETIC_ADD,
  ADAM_ARITHMETIC_SUB,
  ADAM_ARITHMETIC_MUL,
  ADAM_ARITHMETIC_DIV
} AdamArithmeticKind;

typedef enum {
  ADAM_BINARY_ADD,
  ADAM_BINARY_SUB,
  ADAM_BINARY_MUL,
  ADAM_BINARY_DIV,
  ADAM_BINARY_EQUAL,
  ADAM_BINARY_NOT_EQUAL,
  ADAM_BINARY_LESS,
  ADAM_BINARY_LESS_EQUAL,
  ADAM_BINARY_GREATER,
  ADAM_BINARY_GREATER_EQUAL,
  ADAM_BINARY_AND,
  ADAM_BINARY_OR
} AdamBinaryOperator;

char *adam_copy_string(const char *text, size_t length);

#endif
