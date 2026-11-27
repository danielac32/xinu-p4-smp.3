#ifndef TINYVM_STRINGS_H
#define TINYVM_STRINGS_H

#include "common.h"

void strings_init(Bytecode *bc);
int strings_add(Bytecode *bc, const char *str, int len);
const char *strings_get(Bytecode *bc, int idx);
int strings_count(Bytecode *bc);
void strings_free(Bytecode *bc);

#endif
