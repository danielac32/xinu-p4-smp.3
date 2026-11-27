#ifndef TINYVM_BYTECODE_H
#define TINYVM_BYTECODE_H

#include "common.h"

bool bytecode_save(const char *path, Bytecode *bc);
bool bytecode_load(const char *path, Bytecode *bc);

#endif
