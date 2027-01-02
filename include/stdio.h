#ifndef NPKLIBC_STDIO_H
#define NPKLIBC_STDIO_H
#include <bits/features.h>
#include <bits/size_t.h>
#include <bits/null.h>
#include <bits/seek.h>

#define EOF (-1)
#define BUFSIZ 4096
#define FOPEN_MAX 16
#define FILENAME_MAX 4096
#define L_tmpnam 20
#define TMP_MAX 1073741824
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2

#include <bits/file.h>
#include <bits/mbstate.h>
__NPK_BEGIN
typedef struct { long __offset; mbstate_t __state; } fpos_t;
extern FILE *stdin, *stdout, *stderr;
#define stdin stdin
#define stdout stdout
#define stderr stderr

void perror(const char *);
#if __NPK_C23
#define scanf __npk_c23_scanf
#define fscanf __npk_c23_fscanf
#define sscanf __npk_c23_sscanf
#define vscanf __npk_c23_vscanf
#define vfscanf __npk_c23_vfscanf
#define vsscanf __npk_c23_vsscanf
#endif
int scanf(const char *__restrict, ...);
int fscanf(FILE *__restrict, const char *__restrict, ...);
int sscanf(const char *__restrict, const char *__restrict, ...);
int vscanf(const char *__restrict, __builtin_va_list);
int vfscanf(FILE *__restrict, const char *__restrict, __builtin_va_list);
int vsscanf(const char *__restrict, const char *__restrict, __builtin_va_list);
int printf(const char *__restrict, ...);
int fprintf(FILE *__restrict, const char *__restrict, ...);
int sprintf(char *__restrict, const char *__restrict, ...);
int snprintf(char *__restrict, size_t, const char *__restrict, ...);
int vprintf(const char *__restrict, __builtin_va_list);
int vfprintf(FILE *__restrict, const char *__restrict, __builtin_va_list);
int vsprintf(char *__restrict, const char *__restrict, __builtin_va_list);
int vsnprintf(char *__restrict, size_t, const char *__restrict, __builtin_va_list);
#if __NPK_DEFAULT || __NPK_POSIX(202405L)
int asprintf(char **__restrict, const char *__restrict, ...);
int vasprintf(char **__restrict, const char *__restrict, __builtin_va_list);
#endif

FILE *tmpfile(void);
char *tmpnam(char *);
int remove(const char *);
int rename(const char *, const char *);
FILE *fopen(const char *__restrict, const char *__restrict);
FILE *freopen(const char *__restrict, const char *__restrict, FILE *__restrict);
int fclose(FILE *);
int fflush(FILE *);
void setbuf(FILE *__restrict, char *__restrict);
int setvbuf(FILE *__restrict, char *__restrict, int, size_t);
size_t fread(void *__restrict, size_t, size_t, FILE *__restrict);
size_t fwrite(const void *__restrict, size_t, size_t, FILE *__restrict);
int fgetc(FILE *);
int getc(FILE *);
int getchar(void);
int ungetc(int, FILE *);
char *fgets(char *__restrict, int, FILE *__restrict);
int fputc(int, FILE *);
int putc(int, FILE *);
int putchar(int);
int fputs(const char *__restrict, FILE *__restrict);
int puts(const char *);
int feof(FILE *);
int ferror(FILE *);
void clearerr(FILE *);
long ftell(FILE *);
int fseek(FILE *, long, int);
int fgetpos(FILE *__restrict, fpos_t *__restrict);
int fsetpos(FILE *, const fpos_t *);
void rewind(FILE *);

#if __NPK_GNU || __NPK_POSIX(199506L) || __NPK_XOPEN(500)
void flockfile(FILE *);
int ftrylockfile(FILE *);
void funlockfile(FILE *);
int getc_unlocked(FILE *);
int getchar_unlocked(void);
int putc_unlocked(int, FILE *);
int putchar_unlocked(int);
#endif
#if __NPK_POSIX_ANY
#include <sys/types.h>
FILE *fdopen(int, const char *);
int fileno(FILE *);
int fseeko(FILE *, off_t, int);
off_t ftello(FILE *);
#define L_ctermid 9
char *ctermid(char *);
FILE *popen(const char *, const char *);
int pclose(FILE *);
#endif
#if __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(500)
#include <bits/va_list.h>
#endif
#if __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(700)
int renameat(int, const char *, int, const char *);
int dprintf(int, const char *__restrict, ...);
int vdprintf(int, const char *__restrict, __builtin_va_list);
ssize_t getline(char **__restrict, size_t *__restrict, FILE *__restrict);
ssize_t getdelim(char **__restrict, size_t *__restrict, int, FILE *__restrict);
FILE *fmemopen(void *__restrict, size_t, const char *__restrict);
FILE *open_memstream(char **, size_t *);
#endif
#if __NPK_LFS64
#include <sys/types.h>
typedef fpos_t fpos64_t;
FILE *fopen64(const char *__restrict, const char *__restrict);
FILE *freopen64(const char *__restrict, const char *__restrict, FILE *__restrict);
FILE *tmpfile64(void);
int fseeko64(FILE *, off64_t, int);
off64_t ftello64(FILE *);
int fgetpos64(FILE *__restrict, fpos64_t *__restrict);
int fsetpos64(FILE *, const fpos64_t *);
#endif
__NPK_END
#endif
