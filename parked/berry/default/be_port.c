/*
 * be_port.c — costura de Berry con Xinu ESP32-P4.
 *
 * Sustituye la libc por: PSRAM para el heap de la VM, FAT (fl_*) para los
 * modulos .bec de la microSD y la consola del kernel para print().
 * No hay REPL ni entrada de teclado: las apps se lanzan con `berry <script>`.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <kernel.h>
#include <device.h>
#include <stdio.h>
#include <string.h>
#include <memory.h>
#include <fat_filelib.h>

#include "berry.h"
#include "be_mem.h"
#include "be_sys.h"

#ifndef SEEK_SET
#define SEEK_SET 0
#endif
#ifndef SEEK_END
#define SEEK_END 2
#endif

/* Berry usa estos cuando BE_EXPLICIT_* estan definidos en berry_conf.h. */
void berry_abort(void)
{
    kprintf("[berry] abort\r\n");
    while (1) { sleep(1000); }
}

void berry_exit(int code)
{
    kprintf("[berry] exit(%d)\r\n", code);
    kill(gettid());
}

/* Unico real que el VM usa sin modulo math: operador % con double. */
double fmod(double x, double y)
{
    int n;

    if (y == 0.0) return 0.0;
    n = (int)(x / y);
    return x - (double)n * y;
}

BERRY_API void be_writebuffer(const char *buffer, size_t length)
{
    size_t i;

    for (i = 0; i < length; i++)
        putchar((int)(unsigned char)buffer[i]);
}

BERRY_API char *be_readstring(char *buffer, size_t size)
{
    (void)buffer;
    (void)size;
    return NULL;                    /* sin REPL en el kernel */
}

void *be_fopen(const char *filename, const char *modes)
{
    if (filename == NULL || modes == NULL) return NULL;
    return fl_fopen(filename, modes);
}

int be_fclose(void *hfile)
{
    if (hfile == NULL) return 0;
    fl_fclose(hfile);
    return 0;
}

size_t be_fwrite(void *hfile, const void *buffer, size_t length)
{
    if (hfile == NULL) return 0;
    return (size_t)fl_fwrite(buffer, 1, (int)length, hfile);
}

size_t be_fread(void *hfile, void *buffer, size_t length)
{
    if (hfile == NULL) return 0;
    return (size_t)fl_fread(buffer, 1, (int)length, hfile);
}

char *be_fgets(void *hfile, void *buffer, int size)
{
    if (hfile == NULL) return NULL;
    return fl_fgets((char *)buffer, size, hfile);
}

int be_fseek(void *hfile, long offset)
{
    if (hfile == NULL) return -1;
    return fl_fseek(hfile, offset, SEEK_SET);
}

long int be_ftell(void *hfile)
{
    if (hfile == NULL) return -1;
    return fl_ftell(hfile);
}

long int be_fflush(void *hfile)
{
    (void)hfile;                    /* FAT sin buffer de escritura propio */
    return 0;
}

size_t be_fsize(void *hfile)
{
    long end, old;

    if (hfile == NULL) return 0;
    old = fl_ftell(hfile);
    fl_fseek(hfile, 0, SEEK_END);
    end = fl_ftell(hfile);
    fl_fseek(hfile, old, SEEK_SET);
    return (size_t)(end < 0 ? 0 : end);
}

int be_isdir(const char *path)
{
    FL_DIR d;

    if (path == NULL) return 0;
    return fl_opendir(path, &d) != NULL;
}

int be_isfile(const char *path)
{
    void *f;

    if (path == NULL) return 0;
    f = fl_fopen(path, "r");
    if (f == NULL) return 0;
    fl_fclose(f);
    return 1;
}

int be_isexist(const char *path)
{
    return be_isfile(path) || be_isdir(path);
}

char *be_getcwd(char *buf, size_t size)
{
    if (size > 0) buf[0] = '/';
    if (size > 1) buf[1] = 0;
    return buf;
}

int be_chdir(const char *path)
{
    (void)path;
    return 0;                       /* siempre en la raiz de la SD */
}

int be_mkdir(const char *path)
{
    return fl_createdirectory(path) == 0 ? 0 : -1;
}

int be_unlink(const char *filename)
{
    return fl_remove(filename) == 0 ? 0 : -1;
}

int be_dirfirst(bdirinfo *info, const char *path)
{
    FL_DIR *d;

    if (info == NULL || path == NULL) return -1;
    d = (FL_DIR *) psram_malloc(sizeof(FL_DIR));
    if (d == NULL) return -1;
    if (fl_opendir(path, d) == NULL)
    {
        psram_free(d);
        return -1;
    }
    info->dir = d;
    info->file = NULL;
    info->name = NULL;
    return be_dirnext(info);
}

int be_dirnext(bdirinfo *info)
{
    fl_dirent entry;

    if (info == NULL || info->dir == NULL) return -1;
    if (fl_readdir((FL_DIR *)info->dir, &entry) != 0) return -1;
    info->file = psram_malloc(strlen(entry.filename) + 1);
    if (info->file == NULL) return -1;
    strcpy((char *)info->file, entry.filename);
    info->name = (const char *)info->file;
    return 0;
}

int be_dirclose(bdirinfo *info)
{
    if (info == NULL || info->dir == NULL) return -1;
    fl_closedir((FL_DIR *)info->dir);
    psram_free(info->dir);
    if (info->file != NULL) psram_free(info->file);
    info->dir = NULL;
    info->file = NULL;
    info->name = NULL;
    return 0;
}
