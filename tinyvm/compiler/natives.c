#include "natives.h"
#include "../lib/strings_tinyvm.h"
#include <string.h>
/*
 * Genera la tabla NATIVES[] (que usa el compilador para saber nombres y
 * aridad de cada llamada del sistema) a partir de la fuente unica
 * native_list.inc. Este archivo lo enlazan tvmc Y tvm.
 */
#define NATIVES_CORE
#define NATIVES_HARDWARE
#define NATIVE_N(name, min_a, max_a) { #name, min_a, max_a },
const Native NATIVES[] = {
#include "../lib/native_list.inc"
};
#undef NATIVE_N
#undef NATIVES_CORE
#undef NATIVES_HARDWARE

const int NATIVE_COUNT = (int)(sizeof(NATIVES) / sizeof(NATIVES[0]));

int native_lookup(const char *name, size_t len) {
    for (int i = 0; i < NATIVE_COUNT; i++) {
        if (strlen(NATIVES[i].name) == len &&
            strncmp(NATIVES[i].name, name, len) == 0) {
            return i;
        }
    }
    return -1;
}
