/* printf/fprintf/sprintf/snprintf para apps shecc.
 * Captura a0..a5 y construye un va_list RV32 para usar _doprnt de Xinu. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <device.h>
#include <shecc_printf.h>

/* RV32 ILP32: va_list es un array de un struct con estos campos. */
typedef struct {
    unsigned int gp_offset;
    unsigned int fp_offset;
    void *overflow_arg_area;
    void *reg_save_area;
} sh_va_t;
typedef sh_va_t sh_va_list[1];

struct sh_buf { char *p; int cap; int len; };

static int sh_buf_putc(int c, uintptr_t arg)
{
    struct sh_buf *b = (struct sh_buf *)arg;
    if (b->len + 1 < b->cap)
        b->p[b->len] = (char)c;
    b->len++;
    return c;
}

__attribute__((used)) static int sh_doprnt_impl(int kind, uintptr_t sp)
{
    unsigned int *r = (unsigned int *)sp;   /* a0..a5 guardados por el wrapper */
    sh_va_list ap;
    const char *fmt;
    struct sh_buf b;
    uintptr_t arg;
    int (*putf)(int, uintptr_t);
    int nargs;

    ap[0].reg_save_area = r;
    ap[0].overflow_arg_area = (void *)(sp + 24);
    ap[0].fp_offset = 48;
    ap[0].gp_offset = 0;

    if (kind == 0) {            /* printf(fmt, ...) */
        fmt = (const char *)r[0];
        nargs = 1;
        putf = (int (*)(int, uintptr_t))fputc;
        arg = (uintptr_t)stdout;
    } else if (kind == 1) {     /* fprintf(fd, fmt, ...) */
        fmt = (const char *)r[1];
        nargs = 2;
        putf = (int (*)(int, uintptr_t))fputc;
        arg = (uintptr_t)r[0];
    } else if (kind == 2) {     /* sprintf(buf, fmt, ...) */
        fmt = (const char *)r[1];
        nargs = 2;
        b.p = (char *)r[0];
        b.cap = 0x7FFFFFFF;
        b.len = 0;
        putf = sh_buf_putc;
        arg = (uintptr_t)&b;
    } else {                    /* snprintf(buf, n, fmt, ...) */
        fmt = (const char *)r[2];
        nargs = 3;
        b.p = (char *)r[0];
        b.cap = (int)r[1];
        b.len = 0;
        putf = sh_buf_putc;
        arg = (uintptr_t)&b;
    }

    ap[0].gp_offset = nargs * 4;
    if (ap[0].gp_offset > 24)
        ap[0].gp_offset = 24;

    return _doprnt(fmt, (void *)ap, putf, arg);
}

#define SHIM(name, kind)                                                  \
__attribute__((naked)) void name(void)                                    \
{                                                                         \
    __asm__ volatile(                                                     \
        "addi sp, sp, -64\n"                                              \
        "sw ra, 60(sp)\n"                                                 \
        "sw a0, 0(sp)\nsw a1, 4(sp)\nsw a2, 8(sp)\n"                     \
        "sw a3, 12(sp)\nsw a4, 16(sp)\nsw a5, 20(sp)\n"                  \
        "addi a0, zero, " #kind "\n"                                      \
        "addi a1, sp, 0\n"                                                \
        "call sh_doprnt_impl\n"                                           \
        "lw ra, 60(sp)\n"                                                 \
        "addi sp, sp, 64\n"                                               \
        "ret\n");                                                         \
}

SHIM(sh_printf, 0)
SHIM(sh_fprintf, 1)
SHIM(sh_sprintf, 2)
SHIM(sh_snprintf, 3)
