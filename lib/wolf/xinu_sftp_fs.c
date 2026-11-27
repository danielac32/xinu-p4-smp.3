/* xinu_sftp_fs.c - traduccion del backend de archivos de wolfSSH a la FAT
 * de Xinu (fatfs/ + shell/fsutil.c).  Las rutas que recibe son absolutas y
 * normalizadas por wolfSSH; fs_cwd solo se usa como respuesta a REALPATH. */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <stdio.h>
#include <string.h>
#include <fsutil.h>
#include <fat_filelib.h>
#include <wolfssh/ssh.h>
#include <wolfssh/wolfsftp.h>
#include "myFilesystem.h"

xinu_fl_file *xinu_sftp_open(const char *path, int flags)
{
    const char *mode = "r";
    int rw = flags & 0x03;

    if ((flags & WOLFSSH_O_TRUNC) && (flags & WOLFSSH_O_CREAT))
    {
        /* fl_fopen("w") no trunca un fichero ya existente en esta FAT. */
        if (fs_exists(path))
            fl_remove(path);
    }

    /* Un FXF_CREAT/FXF_TRUNC del cliente debe abrirse con "w"/"w+": esta
     * FAT no crea el fichero con "r+", y escribir sobre un handle asi
     * acababa pisando la tabla de entradas del directorio. */
    if (flags & (WOLFSSH_O_CREAT | WOLFSSH_O_TRUNC))
        mode = (rw == WOLFSSH_O_RDONLY) ? "w+" : "w";
    else if (rw == WOLFSSH_O_RDWR)
        mode = "r+";
    else if (rw == WOLFSSH_O_WRONLY)
        mode = (flags & WOLFSSH_O_APPEND) ? "a" : "w";
    else
        mode = "r";

    return (xinu_fl_file *)fl_fopen(path, mode);
}

int xinu_sftp_close(xinu_fl_file *f)
{
    if (f == NULL)
        return -1;
    /* Esta FAT no siempre vuelca el sector sucio al cerrar; sin el flush
     * explicito el fichero recien subido se lee con datos del directorio. */
    fl_fflush(f);
    fl_fclose(f);
    return 0;
}

int xinu_sftp_read(xinu_fl_file *f, void *buf, unsigned int sz)
{
    if (f == NULL || sz == 0)
        return 0;
    return fl_fread(buf, 1, (int)sz, f);
}

int xinu_sftp_write(xinu_fl_file *f, const void *buf, unsigned int sz)
{
    if (f == NULL || sz == 0)
        return 0;
    return fl_fwrite(buf, 1, (int)sz, f);
}

int xinu_sftp_pread(xinu_fl_file *f, void *buf, unsigned int sz,
                    const unsigned int *off)
{
    long old;
    int n;

    if (f == NULL || off == NULL || off[1] != 0)
        return -1;
    /* La FAT devuelve -1 al leer mas alla del final; SFTP espera 0 = EOF. */
    if ((long)off[0] >= (long)((FL_FILE *)f)->filelength)
        return 0;
    old = fl_ftell(f);
    if (fl_fseek(f, (long)off[0], SEEK_SET) != 0)
        return -1;
    n = fl_fread(buf, 1, (int)sz, f);
    fl_fseek(f, old, SEEK_SET);
    if (n < 0)
        n = 0;
    return n;
}

int xinu_sftp_pwrite(xinu_fl_file *f, const void *buf, unsigned int sz,
                     const unsigned int *off)
{
    int n;

    if (f == NULL || off == NULL || off[1] != 0)
        return -1;
    if (fl_fseek(f, (long)off[0], SEEK_SET) != 0)
        return -1;
    n = fl_fwrite(buf, 1, (int)sz, f);
    /* No reponer el cursor: fl_fwrite ya avanza bytenum y un fseek posterior
     * descarta el sector pendiente de volcar. */
    return n;
}

long xinu_sftp_tell(xinu_fl_file *f)
{
    return (f == NULL) ? -1L : fl_ftell(f);
}

int xinu_sftp_seek(xinu_fl_file *f, long off, int whence)
{
    if (f == NULL)
        return -1;
    return fl_fseek(f, off, whence);
}

int xinu_sftp_fstat(xinu_fl_file *f, struct xinu_sftp_stat *st)
{
    if (f == NULL || st == NULL)
        return -1;
    memset(st, 0, sizeof(*st));
    st->st_size = (long)((FL_FILE *)f)->filelength;
    st->st_mode = 0100644;
    return 0;
}

int xinu_sftp_stat(const char *path, struct xinu_sftp_stat *st)
{
    xinu_fl_file *f;

    if (path == NULL || st == NULL)
        return -1;

    memset(st, 0, sizeof(*st));
    if (fl_is_dir(path))
    {
        st->st_mode = 0040755;
        return 0;
    }

    f = (xinu_fl_file *)fl_fopen(path, "r");
    if (f == NULL)
        return -1;

    st->st_size = (long)((FL_FILE *)f)->filelength;
    st->st_mode = 0100644;
    fl_fclose(f);
    return 0;
}

xinu_sftp_dir *xinu_sftp_opendir(const char *path)
{
    xinu_sftp_dir *d;

    if (path == NULL)
        return NULL;
    d = (xinu_sftp_dir *)XMALLOC(sizeof(*d), NULL, 0);
    if (d == NULL)
        return NULL;
    memset(d, 0, sizeof(*d));

    if (fl_opendir(path, &d->dir) == NULL)
    {
        XFREE(d, NULL, 0);
        return NULL;
    }
    return d;
}

struct dirent *xinu_sftp_readdir(xinu_sftp_dir *d)
{
    fl_dirent ent;
    size_t n;

    if (d == NULL)
        return NULL;
    if (fl_readdir(&d->dir, &ent) != 0)
        return NULL;

    n = strlen(ent.filename);
    if (n >= sizeof(d->entry.d_name))
        n = sizeof(d->entry.d_name) - 1;
    memcpy(d->entry.d_name, ent.filename, n);
    d->entry.d_name[n] = '\0';
    return &d->entry;
}

int xinu_sftp_closedir(xinu_sftp_dir *d)
{
    if (d == NULL)
        return -1;
    fl_closedir(&d->dir);
    XFREE(d, NULL, 0);
    return 0;
}

int xinu_sftp_mkdir(const char *path, unsigned int mode)
{
    (void)mode;
    if (path == NULL)
        return -1;
    return (fl_createdirectory(path) == 1) ? 0 : -1;
}

int xinu_sftp_rmdir(const char *path)
{
    if (path == NULL)
        return -1;
    return (fl_removedirectory(path) == 0) ? 0 : -1;
}

int xinu_sftp_remove(const char *path)
{
    if (path == NULL)
        return -1;
    return (fl_remove(path) == 0) ? 0 : -1;
}

int xinu_sftp_rename(const char *old, const char *new)
{
    if (old == NULL || new == NULL)
        return -1;
    if (fs_exists(new))
        fl_remove(new);
    return (fs_copy(old, new) == OK) ? 0 : -1;
}

char *xinu_sftp_getcwd(char *buf, int sz)
{
    if (buf == NULL || sz <= 0)
        return NULL;
    strncpy(buf, fs_cwd, (size_t)sz - 1);
    buf[sz - 1] = '\0';
    return buf;
}

int xinu_sftp_unsupported(void)
{
    return -1;
}

/* Fecha fija para la columna de fecha del `ls' SFTP: el kernel no mantiene
 * hora de calendario y WLOCALTIME debe devolver una struct valida. */
int xinu_sftp_localtime(const time_t *t, struct tm *out)
{
    (void)t;
    if (out == NULL)
        return 0;
    memset(out, 0, sizeof(*out));
    out->tm_mday = 1;
    out->tm_mon = 0;
    out->tm_year = 120;             /* 2020 */
    return 1;
}

void xinu_sftp_attr_helper(WS_SFTP_FILEATRB *atr, struct xinu_sftp_stat *s)
{
    memset(atr, 0, sizeof(*atr));
    atr->flags |= WOLFSSH_FILEATRB_SIZE;
    atr->sz[0] = (word32)s->st_size;
    atr->flags |= WOLFSSH_FILEATRB_UIDGID;
    atr->uid = s->st_uid;
    atr->gid = s->st_gid;
    atr->flags |= WOLFSSH_FILEATRB_PERM;
    atr->per = s->st_mode;
    atr->flags |= WOLFSSH_FILEATRB_TIME;
    atr->mtime = s->st_mtime;
}

int SFTP_GetAttributes(void *fs, const char *fileName, WS_SFTP_FILEATRB *atr,
                       byte noFollow, void *heap)
{
    struct xinu_sftp_stat st;

    (void)fs;
    (void)noFollow;
    (void)heap;
    if (xinu_sftp_stat(fileName, &st) != 0)
        return WS_BAD_FILE_E;
    xinu_sftp_attr_helper(atr, &st);
    return WS_SUCCESS;
}

int SFTP_GetAttributes_Handle(WOLFSSH *ssh, WFD fd, char *name,
                              WS_SFTP_FILEATRB *atr)
{
    struct xinu_sftp_stat st;

    (void)ssh;
    (void)name;
    if (xinu_sftp_fstat(fd, &st) != 0)
        return WS_BAD_FILE_E;
    xinu_sftp_attr_helper(atr, &st);
    return WS_SUCCESS;
}
