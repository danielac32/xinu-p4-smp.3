/* tinyvm_mem.h - todas las asignaciones de TinyVM van a la PSRAM.
 *
 * Bytecode pesa ~1 MB (128 funciones x 8 KB de codigo); el heap L2MEM tiene
 * ~390 KB, asi que malloc/calloc fallaban y la VM moria.  Se usan los
 * envoltorios tvm_* sobre psram_malloc/psram_calloc/psram_free.
 */
#ifndef TINYVM_MEM_H
#define TINYVM_MEM_H

#include <stddef.h>
#include <stdint.h>
#include <memory.h>

static inline void *tvm_malloc(size_t n)
{
    return psram_malloc((uintptr_t)n);
}

static inline void *tvm_calloc(size_t n, size_t s)
{
    return psram_calloc(n, s);
}

static inline void *tvm_realloc(void *p, size_t n)
{
    return psram_realloc(p, n);
}

static inline void tvm_free(void *p)
{
    psram_free(p);
}

#endif /* TINYVM_MEM_H */
