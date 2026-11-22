#include "adam/diagnostics.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

void adam_diagnostic(AdamSource *source, AdamLocation location,
                     const char *category, const char *format, ...) {
  source->has_error = true;
  fprintf(stderr, "%s:%u:%u: %s: ", source->filename, location.line,
          location.column, category);
  va_list arguments;
  va_start(arguments, format);
  vfprintf(stderr, format, arguments);
  va_end(arguments);
  fputc('\n', stderr);

  size_t line_start = location.offset;
  while (line_start > 0 && source->text[line_start - 1] != '\n') {
    line_start--;
  }
  size_t line_end = location.offset;
  while (line_end < source->length && source->text[line_end] != '\n') {
    line_end++;
  }
  fprintf(stderr, "\n    %.*s\n    ", (int)(line_end - line_start),
          source->text + line_start);
  for (size_t i = line_start; i < location.offset; i++) {
    fputc(source->text[i] == '\t' ? '\t' : ' ', stderr);
  }
  fputs("^\n", stderr);
}

void adam_internal_error(const char *stage, const char *message) {
  fprintf(stderr, "adam: internal error during %s: %s\n", stage, message);
}