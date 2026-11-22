#ifndef ADAM_CODEGEN_H
#define ADAM_CODEGEN_H

#include "adam/air.h"

bool adam_generate_arm64(const AdamAirProgram *air, char **assembly);

#endif
