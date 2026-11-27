/* xinu_wolf_port.c - glue wolfSSL/wolfSSH <-> Xinu */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <memory.h>

/* XMALLOC_OVERRIDE hooks declarados en user_settings.h */
/* wolfSSH reserva ventanas y buffers grandes; el heap de L2MEM solo tiene
 * ~350 KB.  Se usa la PSRAM (31 MB libres) y se cae a malloc si el heap
 * PSRAM aun no esta disponible. */
void *xinu_wolf_malloc(unsigned long n)
{
    return psram_malloc((uintptr_t)n);
}

void *xinu_wolf_realloc(void *p, unsigned long n)
{
    return psram_realloc(p, (size_t)n);
}

void xinu_wolf_free(void *p)
{
    psram_free(p);
}

int xinu_strcasecmp(const char *s1, const char *s2)
{
    unsigned char c1, c2;
    if (s1 == s2) return 0;
    if (!s1) return -1;
    if (!s2) return 1;
    do {
        c1 = (unsigned char)tolower((unsigned char)*s1++);
        c2 = (unsigned char)tolower((unsigned char)*s2++);
    } while (c1 && c1 == c2);
    return (int)c1 - (int)c2;
}

/* RNG simple para bring-up; reemplazar por TRNG HW de ESP32-P4. */
static unsigned int xinu_rng_state = 2463534242u;
int xinu_rng_generate_block(unsigned char *output, unsigned int sz)
{
    unsigned int i;
    unsigned long t;
    if (!output) return -1;
    __asm__ volatile("rdcycle %0" : "=r"(t));
    xinu_rng_state ^= (unsigned int)t;
    for (i = 0; i < sz; i++) {
        xinu_rng_state ^= xinu_rng_state << 13;
        xinu_rng_state ^= xinu_rng_state >> 17;
        xinu_rng_state ^= xinu_rng_state << 5;
        output[i] = (unsigned char)(xinu_rng_state & 0xff);
    }
    return 0;
}

/* vsnprintf/strtok_r para wolfSSH en Xinu */
extern int _doprnt(const char *fmt, va_list ap,
                   int (*putc_func)(int, uintptr_t), uintptr_t putc_arg);

struct xinu_sn_state { char *s; char *end; };
static int xinu_sn_putc(int c, uintptr_t arg)
{
    struct xinu_sn_state *st = (struct xinu_sn_state *)arg;
    if (st->s < st->end)
        *st->s++ = (char)c;
    return (unsigned char)c;
}

int vsnprintf(char *str, size_t size, const char *fmt, va_list ap)
{
    struct xinu_sn_state st;
    int n;
    if (!str || (int)size < 0) return -1;
    st.s = str;
    st.end = str + (size > 0 ? size - 1 : 0);
    n = _doprnt(fmt, ap, xinu_sn_putc, (uintptr_t)&st);
    if (size > 0) *st.s = '\0';
    return n;
}

char *strtok_r(char *s, const char *delim, char **saveptr)
{
    char *p;
    const char *d;
    if (!saveptr) return NULL;
    if (s) *saveptr = s;
    p = *saveptr;
    if (!p) return NULL;
    /* skip leading delimiters */
    while (*p) {
        for (d = delim; *d; d++) if (*p == *d) break;
        if (!*d) break;
        p++;
    }
    if (*p == '\0') { *saveptr = NULL; return NULL; }
    s = p;
    while (*p) {
        for (d = delim; *d; d++) if (*p == *d) { *p++ = '\0'; *saveptr = p; return s; }
        p++;
    }
    *saveptr = NULL;
    return s;
}
