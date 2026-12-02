#ifndef _TCC_GLUE_H_
#define _TCC_GLUE_H_
#include <stddef.h>
long tcc_time_stub(long *t);
void *tcc_localtime_stub(const long *t);
int tcc_generic_stub(void);
extern int tcc_errno;
void *tcc_fopen(const char *, const char *);
int tcc_fclose(void *);
size_t tcc_fread(void *, size_t, size_t, void *);
size_t tcc_fwrite(const void *, size_t, size_t, void *);
int tcc_fseek(void *, long, int);
long tcc_ftell(void *);
void *tcc_fdopen(int, const char *);
int tcc_fflush(void *);
int tcc_putchar(int);
int tcc_puts(const char *);
int tcc_remove(const char *);
char *tcc_getcwd(char *, size_t);
char *tcc_strerror(int);
int tcc_stub0(void);
long tcc_lseek(int, long, int);
unsigned long tcc_strtoul(const char *, char **, int);
#endif
