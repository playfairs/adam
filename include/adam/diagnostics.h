#ifndef ADAM_DIAGNOSTICS_H
#define ADAM_DIAGNOSTICS_H

#include "adam/core.h"

void adam_diagnostic(AdamSource *source, AdamLocation location,
                     const char *category, const char *format, ...);
void adam_internal_error(const char *stage, const char *message);

#endif
