/* E/S Xinu para la libc de shecc: resuelta desde exports.c, sin syscalls. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <kernel.h>
#include <thread.h>
#include <device.h>
#include <fsutil.h>
#include <memory.h>

#define XINU_MAX_FILES 16
static void *xinu_files[XINU_MAX_FILES];

static void *xinu_file(void *f)
{
    int fd = (int)(long)f - 1;
    if (fd < 0 || fd >= XINU_MAX_FILES)
        return NULL;
    return xinu_files[fd];
}

int xinu_puts(int fd, const char *buf, int len)
{
    int dev = (fd == 1 || fd == 2) ? stdout : fd; /* tracer y errores a la consola */
    int i;
    for (i = 0; i < len; i++)
        (void)putc(dev, buf[i]);
    return len;
}

void *xinu_fopen(const char *path, const char *mode)
{
    void *f;
    int i;
    if (!path || !mode)
        return NULL;
    f = fl_fopen(path, mode[0] == 'r' ? "r" : "w");
    if (!f)
        return NULL;
    for (i = 0; i < XINU_MAX_FILES; i++)
        if (!xinu_files[i]) {
            xinu_files[i] = f;
            return (void *)(long)(i + 1);
        }
    fl_fclose(f);
    return NULL;
}

int xinu_fclose(void *f)
{
    void *fl = xinu_file(f);
    if (!fl)
        return -1;
    fl_fclose(fl);
    xinu_files[(int)(long)f - 1] = NULL;
    return 0;
}

int xinu_fgetc(void *f)
{
    void *fl = xinu_file(f);
    return fl ? fl_fgetc(fl) : -1;
}

int xinu_fputc(int c, void *f)
{
    void *fl = xinu_file(f);
    return fl ? fl_fputc(c, fl) : -1;
}

int xinu_fwrite(const void *buf, int size, int n, void *f)
{
    const char *p = (const char *)buf;
    int i, total = size * n;
    for (i = 0; i < total; i++)
        if (xinu_fputc(p[i], f) < 0)
            return i / size;
    return n;
}

int xinu_fseek(void *f, long off, int whence)
{
    void *fl = xinu_file(f);
    long target, cur, base;
    if (!fl) return -1;
    cur = fl_ftell(fl);
    /* tamanno actual del fichero si esta disponible */
    base = 0;
    if (whence == 1) base = cur;            /* SEEK_CUR */
    else if (whence == 2) {                 /* SEEK_END */
        fl_fseek(fl, 0, 2);                 /* ir al fin */
        base = fl_ftell(fl);
        fl_fseek(fl, cur, 0);               /* restaurar */
    }
    target = base + off;
    /* FAT no extiende con fseek past-EOF; rellenar con ceros. */
    if (target > cur) {
        long pad = target - cur;
        while (pad-- > 0) {
            if (fl_fputc(0, fl) < 0) break;
        }
    }
    return fl_fseek(fl, target, 0 /* SEEK_SET */);
}

long xinu_ftell(void *f)
{
    void *fl = xinu_file(f);
    return fl ? fl_ftell(fl) : -1;
}

int xinu_chmod(const char *path, int mode)
{
    (void)path;
    (void)mode;
    return 0;
}

void xinu_exit(int code)
{
    printf("elf: exit(%d)\r\n", code);
    kill(gettid());
    for (;;) { ; }
}

void *xinu_malloc(int size) { return psram_malloc((size_t)size); }
void xinu_free(void *ptr)
{
    uintptr_t p = (uintptr_t)ptr;
    if (p >= 0x48000000UL && p < 0x49FF8000UL)
        psram_free(ptr);
}

void xinu_hex(unsigned int v)
{
    static const char h[] = "0123456789abcdef";
    char s[10];
    int i;
    s[0]='0'; s[1]='x';
    for (i = 0; i < 8; i++)
        s[2+i] = h[(v >> ((7-i)*4)) & 0xf];
    s[10] = 0;
    printf("%s\r\n", s);
}
