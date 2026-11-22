#include "adam/core.h"

#include <stdlib.h>
#include <string.h>

char *adam_copy_string(const char *text, size_t length) {
  char *copy = malloc(length + 1);
  if (copy == NULL) {
    return NULL;
  }
  memcpy(copy, text, length);
  copy[length] = '\0';
  return copy;
}
