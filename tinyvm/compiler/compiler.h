#ifndef TINYVM_COMPILER_H
#define TINYVM_COMPILER_H

#include "../lib/common.h"

bool compile_source(const char *source, Bytecode *bc);
void compile_meta(const char *source, Bytecode *bc);

#endif
