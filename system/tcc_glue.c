/* Stubs y adaptadores minimos para ejecutar TCC dentro de Xinu.
 * Las llamadas de E/S REALES se reenvian a xinu_io.c (FAT sobre fl_*). */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <xinu_io.h>
#include <fat_filelib.h>

struct tcc_tm {
    int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year;
    int tm_wday, tm_yday, tm_isdst;
    long tm_gmtoff;
    const char *tm_zone;
};
static struct tcc_tm tcc_tm0;

int tcc_errno;
long tcc_time_stub(long *t) { if (t) *t = 0; return 0; }
void *tcc_localtime_stub(const long *t) { (void)t; return &tcc_tm0; }
int tcc_generic_stub(void) { return 0; }

/* --- E/S de archivos sobre la API FAT del kernel --- */

/* Salida ELF a buffer en memoria: evita fseek past-EOF sobre FAT. */
#define TCC_MEM_TOKEN ((void *)0x7ffffffeUL)
#define TCC_MEM_SIZE 65536
#define FS_PATH_MAX_LOCAL 256
struct tcc_memfile {
    char buf[TCC_MEM_SIZE];
    long used, pos;
    char filename[FS_PATH_MAX_LOCAL];
};
static struct tcc_memfile tcc_mem;

void *tcc_fopen(const char *path, const char *mode)
{
    if (mode && mode[0] == 'w') {
        int i;
        tcc_mem.used = 0; tcc_mem.pos = 0;
        for (i = 0; i < FS_PATH_MAX_LOCAL - 1 && path[i]; i++)
            tcc_mem.filename[i] = path[i];
        tcc_mem.filename[i] = 0;
        return TCC_MEM_TOKEN;
    }
    return xinu_fopen(path, mode);
}

int tcc_fclose(void *f)
{
    if (f == TCC_MEM_TOKEN) {
        /* Como el shell: la API FAT directa, no la de dispositivos. */
        void *fl = fl_fopen(tcc_mem.filename, "w");
        if (!fl) return -1;
        if (tcc_mem.used > 0)
            fl_fwrite(tcc_mem.buf, 1, (int)tcc_mem.used, fl);
        fl_fclose(fl);
        return 0;
    }
    return xinu_fclose(f);
}
size_t tcc_fread(void *buf, size_t size, size_t n, void *f)
{
    char *p = (char *)buf;
    size_t i, total = size * n;
    for (i = 0; i < total; i++) {
        int c = xinu_fgetc(f);
        if (c < 0) break;
        p[i] = (char)c;
    }
    return size ? i / size : 0;
}
size_t tcc_fwrite(const void *buf, size_t size, size_t n, void *f)
{
    size_t total = size * n, i;
    const char *src = (const char *)buf;
    if (f == TCC_MEM_TOKEN) {
        if (total > 0 && tcc_mem.pos + (long)total <= TCC_MEM_SIZE) {
            for (i = 0; i < total; i++)
                tcc_mem.buf[tcc_mem.pos++] = src[i];
            if (tcc_mem.pos > tcc_mem.used) tcc_mem.used = tcc_mem.pos;
            return n;
        }
        return 0;
    }
    return (size_t)xinu_fwrite(buf, (int)size, (int)n, f);
}
int tcc_fseek(void *f, long off, int whence)
{
    if (f == TCC_MEM_TOKEN) {
        long base = 0, target;
        if (whence == 1) base = tcc_mem.pos;
        else if (whence == 2) base = tcc_mem.used;
        target = base + off;
        if (target < 0) target = 0;
        tcc_mem.pos = target;
        return 0;
    }
    return xinu_fseek(f, off, whence);
}
long tcc_ftell(void *f)
{
    if (f == TCC_MEM_TOKEN) return tcc_mem.pos;
    return xinu_ftell(f);
}
void *tcc_fdopen(int fd, const char *mode) { (void)mode; return (void *)(long)fd; }
int tcc_fflush(void *f) { (void)f; return 0; }
int tcc_putchar(int c) { return xinu_fputc(c, (void *)1); }
int tcc_puts(const char *s)
{
    int i = 0;
    while (s[i]) { xinu_fputc(s[i], (void *)1); i++; }
    xinu_fputc('\n', (void *)1);
    return i;
}
int tcc_remove(const char *p) { (void)p; return -1; }
char *tcc_getcwd(char *b, size_t n)
{
    if (n < 2) return NULL;
    b[0] = '/'; b[1] = 0;
    return b;
}
char *tcc_strerror(int e) { (void)e; return "error"; }

/* Los simbolos que TCC declara y el kernel no tiene: stubs inofensivos.
 * El codigo entero no los usa; solo aparecen por la cabecera de libc. */
int tcc_stub0(void) { return 0; }

long tcc_lseek(int fd, long off, int whence)
{
    return xinu_fseek((void *)(long)fd, off, whence);
}
extern long strtol(const char *, char **, int);
unsigned long tcc_strtoul(const char *s, char **end, int base)
{
    return (unsigned long)strtol(s, end, base);
}
