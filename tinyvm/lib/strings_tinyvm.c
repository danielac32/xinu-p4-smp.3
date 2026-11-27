#include "strings_tinyvm.h"
#include "tinyvm_mem.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
void strings_init(Bytecode *bc) {
    bc->string_count = 0;
}

int strings_add(Bytecode *bc, const char *str, int len) {
    if (bc->string_count >= MAX_STRINGS) {
        fprintf(stderr, "Error: string pool overflow\n");
        return -1;
    }
    char *copy = tvm_malloc(len + 1);
    memcpy(copy, str, len);
    copy[len] = '\0';
    bc->strings[bc->string_count] = copy;
    return bc->string_count++;
}

const char *strings_get(Bytecode *bc, int idx) {
    if (idx < 0 || idx >= bc->string_count) return "";
    return bc->strings[idx];
}

int strings_count(Bytecode *bc) {
    return bc->string_count;
}

void strings_free(Bytecode *bc) {
    for (int i = 0; i < bc->string_count; i++) {
        tvm_free(bc->strings[i]);
        bc->strings[i] = NULL;
    }
    bc->string_count = 0;
}
