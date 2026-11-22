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

typedef enum { ADAM_TYPE_INVALID, ADAM_TYPE_I32, ADAM_TYPE_I64 } AdamType;

typedef enum {
  ADAM_ARITHMETIC_ADD,
  ADAM_ARITHMETIC_SUB,
  ADAM_ARITHMETIC_MUL,
  ADAM_ARITHMETIC_DIV
} AdamArithmeticKind;

char *adam_copy_string(const char *text, size_t length);

#endif
