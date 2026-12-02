/* Glue minimo para ejecutar el compiler shecc como app ELF en Xinu. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <kernel.h>
#include <thread.h>
#include <device.h>
#include <fsutil.h>
#include <memory.h>
#include <shecc_glue.h>

#define SHECC_MAX_FILES 16
static void *shecc_files[SHECC_MAX_FILES];

static void *shecc_file(void *f)
{
    int fd = (int)(long)f - 1;
    if (fd < 0 || fd >= SHECC_MAX_FILES)
        return NULL;
    return shecc_files[fd];
}

void *shecc_fopen(const char *path, const char *mode)
{
    void *f;
    int i;
    if (!path || !mode)
        return NULL;
    f = fl_fopen(path, mode[0] == 'r' ? "r" : "w");
    if (!f)
        return NULL;
    for (i = 0; i < SHECC_MAX_FILES; i++)
        if (!shecc_files[i]) {
            shecc_files[i] = f;
            return (void *)(long)(i + 1);
        }
    fl_fclose(f);
    return NULL;
}

int shecc_fclose(void *f)
{
    void *fl = shecc_file(f);
    if (!fl)
        return -1;
    fl_fclose(fl);
    shecc_files[(int)(long)f - 1] = NULL;
    return 0;
}

int shecc_fflush(void *f) { (void)f; return 0; }
int shecc_chmod(const char *path, int mode) { (void)path; (void)mode; return 0; }

void shecc_abort(void)
{
    printf("shecc abort\r\n");
    kill(gettid());
    for (;;) { ; }
}

int shecc_isalnum(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }
int shecc_isalpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
int shecc_isdigit(int c) { return c >= '0' && c <= '9'; }
int shecc_isxdigit(int c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

void shecc_free_checked(void *ptr)
{
    uintptr_t p = (uintptr_t)ptr;
    if (p >= 0x48000000UL && p < 0x49FF8000UL)
        psram_free(ptr);
}

/* Diagnostico de shecc: lee el primer variadico con ABI GCC real. */
void shecc_fprintf_dbg(int fd, const char *fmt, ...)
{
    va_list ap;
    unsigned int arg;
    (void)fd;
    va_start(ap, fmt);
    arg = va_arg(ap, unsigned int);
    va_end(ap);
    printf("FERR:%s ARG=0x%08x\r\n", fmt, arg);
}
