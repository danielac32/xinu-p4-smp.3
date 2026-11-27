/* myFilesystem.h - backend de archivos para wolfSSH SFTP sobre Xinu fatfs.
 *
 * wolfSSH llama a este puerto cuando se define WOLFSSH_USER_FILESYSTEM.  Las
 * macros W* se traducen a la API `fl_*` de la FAT de Xinu, la misma que usan
 * los comandos de shell/ (ls, cat, cp, mkdir, rm...).  No hay VFS ni
 * descriptores POSIX en el kernel.
 */
#ifndef XINU_WOLF_MYFILESYSTEM_H
#define XINU_WOLF_MYFILESYSTEM_H

#include <stddef.h>
#include <stdint.h>
#include <fat_filelib.h>

typedef struct sFL_FILE xinu_fl_file;
typedef struct fs_dir_list_status xinu_fl_dir;

/* wolfSSH (wolfsftp.h / ssh.h) define estos tipos, pero este header se incluye
 * desde port.h en medio de una inclusion circular; basta el tag. */
typedef struct WS_SFTP_FILEATRB WS_SFTP_FILEATRB;
typedef struct WOLFSSH WOLFSSH;

struct dirent
{
    char d_name[256];
};

typedef struct xinu_sftp_dir
{
    xinu_fl_dir dir;
    struct dirent entry;
} xinu_sftp_dir;

struct xinu_sftp_stat
{
    long st_size;
    unsigned int st_uid;
    unsigned int st_gid;
    unsigned int st_mode;
    unsigned int st_atime;
    unsigned int st_mtime;
};

/* time_t/struct tm minimos: wolfSSH formatea la fecha del `ls' SFTP con
 * WLOCALTIME.  Con el reloj del kernel no tenemos calendar time real, asi que
 * se devuelve una fecha fija y valida. */
typedef unsigned int time_t;
struct tm
{
    int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year;
    int tm_wday, tm_yday, tm_isdst;
};
int xinu_sftp_localtime(const time_t *t, struct tm *out);
#undef WLOCALTIME
#define WLOCALTIME(c,r) xinu_sftp_localtime((c),(r))

#define WSTAT_T struct xinu_sftp_stat
#define WFD      xinu_fl_file *
#define WDIR     xinu_sftp_dir *
#define WFILE    xinu_fl_file
#define WBADFILE ((xinu_fl_file *)0)

#define WS_DELIM '/'
#define WOLFSSH_MAX_FILE_OFFSET 0x7FFFFFFFUL

#define WOLFSSH_O_RDONLY 0x01
#define WOLFSSH_O_WRONLY 0x02
#define WOLFSSH_O_RDWR   0x03
#define WOLFSSH_O_APPEND 0x04
#define WOLFSSH_O_CREAT  0x08
#define WOLFSSH_O_TRUNC  0x10
#define WOLFSSH_O_EXCL   0x20

#define WSEEK_SET 0
#define WSEEK_CUR 1
#define WSEEK_END 2

/* Funciones de traduccion (implementadas en xinu_sftp_fs.c). */
xinu_fl_file *xinu_sftp_open(const char *path, int flags);
int xinu_sftp_close(xinu_fl_file *f);
int xinu_sftp_read(xinu_fl_file *f, void *buf, unsigned int sz);
int xinu_sftp_write(xinu_fl_file *f, const void *buf, unsigned int sz);
int xinu_sftp_pread(xinu_fl_file *f, void *buf, unsigned int sz,
                    const unsigned int *off);
int xinu_sftp_pwrite(xinu_fl_file *f, const void *buf, unsigned int sz,
                     const unsigned int *off);
long xinu_sftp_tell(xinu_fl_file *f);
int xinu_sftp_seek(xinu_fl_file *f, long off, int whence);
int xinu_sftp_stat(const char *path, struct xinu_sftp_stat *st);
int xinu_sftp_fstat(xinu_fl_file *f, struct xinu_sftp_stat *st);
xinu_sftp_dir *xinu_sftp_opendir(const char *path);
struct dirent *xinu_sftp_readdir(xinu_sftp_dir *d);
int xinu_sftp_closedir(xinu_sftp_dir *d);
int xinu_sftp_mkdir(const char *path, unsigned int mode);
int xinu_sftp_rmdir(const char *path);
int xinu_sftp_remove(const char *path);
int xinu_sftp_rename(const char *old, const char *new);
char *xinu_sftp_getcwd(char *buf, int sz);
int xinu_sftp_unsupported(void);

/* Helpers de atributos que wolfSSH espera del puerto de usuario. */
int SFTP_GetAttributes(void *fs, const char *fileName, WS_SFTP_FILEATRB *atr,
                       byte noFollow, void *heap);
int SFTP_GetAttributes_Handle(WOLFSSH *ssh, WFD fd, char *name,
                              WS_SFTP_FILEATRB *atr);

#define WOPEN(fs,f,m,p)          xinu_sftp_open((const char *)(f), (int)(m))
#define WCLOSE(fs,fd)            xinu_sftp_close((fd))
#define WREAD(fs,b,x,s,f)        xinu_sftp_read((f),(b),(unsigned int)(s))
#define WWRITE(fs,fd,b,s)        xinu_sftp_write((fd),(b),(unsigned int)(s))
#define WPREAD(fs,fd,b,s,o)      xinu_sftp_pread((fd),(b),(unsigned int)(s),(o))
#define WPWRITE(fs,fd,b,s,o)     xinu_sftp_pwrite((fd),(b),(unsigned int)(s),(o))
#define WFREAD(fs,b,x,s,f)       xinu_sftp_read((f),(b),(unsigned int)(s))
#define WFWRITE(fs,b,x,s,f)      xinu_sftp_write((f),(b),(unsigned int)(s))
#define WFSEEK(fs,s,o,w)         xinu_sftp_seek((s),(long)(o),(int)(w))
#define WFTELL(fs,s)             xinu_sftp_tell((s))
#define WFSEEK_SUCCESS(r)        ((r) >= 0)
#define WSTAT(fs,p,b)            xinu_sftp_stat((p),(b))
#define WLSTAT(fs,p,b)           xinu_sftp_stat((p),(b))
#define WFSTAT(fs,fd,b)          xinu_sftp_fstat((fd),(b))
#define WOPENDIR(fs,h,c,d)       ((*(c) = xinu_sftp_opendir((d))) == NULL)
#define WCLOSEDIR(fs,d)          xinu_sftp_closedir(*(d))
#define WREADDIR(fs,d)           xinu_sftp_readdir(*(d))
#define WMKDIR(fs,d,m)           xinu_sftp_mkdir((d),(unsigned int)(m))
#define WRMDIR(fs,d)             xinu_sftp_rmdir((d))
#define WREMOVE(fs,d)            xinu_sftp_remove((d))
#define WUNLINK(fs,p)            xinu_sftp_remove((p))
#define WRENAME(fs,o,n)          xinu_sftp_rename((o),(n))
#define WGETCWD(fs,r,rSz)        xinu_sftp_getcwd((r),(int)(rSz))
#define WFOPEN(fs,f,fn,m)        ((*(f) = xinu_sftp_open((fn), WOLFSSH_O_RDONLY)) == NULL)
#define WFCLOSE(fs,f)            xinu_sftp_close((f))
#define WFDOPEN(fs,f,fd,m)       (1)
#define WFDOPENDIR(fs,d,fd)      (1)

/* Operaciones que la FAT de Xinu no ofrece: se responden como "unsupported". */
#define WCHMOD(fs,p,m)           xinu_sftp_unsupported()
#define WFCHMOD(fs,fd,m)         xinu_sftp_unsupported()
#define WCHOWN(fs,p,u,g)         xinu_sftp_unsupported()
#define WFCHOWN(fs,fd,u,g)       xinu_sftp_unsupported()
#define WTRUNCATE(fs,p,s)        xinu_sftp_unsupported()
#define WFTRUNCATE(fs,fd,s)      xinu_sftp_unsupported()
#define WSETTIME(fs,p,a,m)       xinu_sftp_unsupported()
#define WFSETTIME(fs,fd,a,m)     xinu_sftp_unsupported()
#define WUTIMES(fs,p,t)          xinu_sftp_unsupported()
#define WFUTIMES(fs,fd,t)        xinu_sftp_unsupported()

#endif /* XINU_WOLF_MYFILESYSTEM_H */
