#ifndef _SHECC_GLUE_H_
#define _SHECC_GLUE_H_
void *shecc_fopen(const char *path, const char *mode);
int shecc_fclose(void *f);
int shecc_fflush(void *f);
int shecc_chmod(const char *path, int mode);
void shecc_abort(void);
int shecc_isalnum(int c);
int shecc_isalpha(int c);
int shecc_isdigit(int c);
int shecc_isxdigit(int c);
void shecc_free_checked(void *ptr);
void shecc_fprintf_dbg(int fd, const char *fmt, ...);
#endif
