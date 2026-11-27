#ifndef TINYVM_NATIVES_H
#define TINYVM_NATIVES_H

#include <stddef.h>

/*
 * Tabla de funciones nativas (llamadas del lenguaje que resuelve el host).
 * Son funciones integradas del lenguaje: se escriben como nombre(args),
 * p. ej. argc(), arg(0), atoi(s), str(n), hex(n), delay(ms), ...
 * El compilador las convierte a OP_HOST_CALL y la VM las resuelve por nombre.
 */
typedef struct {
    const char *name;   /* nombre en el lenguaje, p.ej. "argc" */
    int min_args;       /* aridad minima */
    int max_args;       /* aridad maxima (-1 = ilimitado) */
} Native;

extern const Native NATIVES[];
extern const int NATIVE_COUNT;

/* devuelve el indice en NATIVES si `name`(len) es nativa, si no -1 */
int native_lookup(const char *name, size_t len);

#endif
