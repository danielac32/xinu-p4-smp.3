#ifndef _XINU_IO_H_
#define _XINU_IO_H_
int xinu_puts(int fd, const char *buf, int len);
void *xinu_fopen(const char *path, const char *mode);
int xinu_fclose(void *f);
int xinu_fgetc(void *f);
int xinu_fputc(int c, void *f);
int xinu_fwrite(const void *buf, int size, int n, void *f);
int xinu_fseek(void *f, long off, int whence);
long xinu_ftell(void *f);
int xinu_chmod(const char *path, int mode);
void xinu_exit(int code);
void *xinu_malloc(int size);
void xinu_free(void *ptr);
void xinu_hex(unsigned int v);
#endif
