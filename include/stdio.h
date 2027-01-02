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
int scanf(const char *restrict, ...);
int fscanf(FILE *restrict, const char *restrict, ...);
int sscanf(const char *restrict, const char *restrict, ...);
int vscanf(const char *restrict, __builtin_va_list);
int vfscanf(FILE *restrict, const char *restrict, __builtin_va_list);
int vsscanf(const char *restrict, const char *restrict, __builtin_va_list);
int printf(const char *restrict, ...);
int fprintf(FILE *restrict, const char *restrict, ...);
int sprintf(char *restrict, const char *restrict, ...);
int snprintf(char *restrict, size_t, const char *restrict, ...);
int vprintf(const char *restrict, __builtin_va_list);
int vfprintf(FILE *restrict, const char *restrict, __builtin_va_list);
int vsprintf(char *restrict, const char *restrict, __builtin_va_list);
int vsnprintf(char *restrict, size_t, const char *restrict, __builtin_va_list);
#if __NPK_GNU || __NPK_POSIX(202405L)
int asprintf(char **restrict, const char *restrict, ...);
int vasprintf(char **restrict, const char *restrict, __builtin_va_list);
#endif

FILE *tmpfile(void);
char *tmpnam(char *);
int remove(const char *);
int rename(const char *, const char *);
FILE *fopen(const char *restrict, const char *restrict);
FILE *freopen(const char *restrict, const char *restrict, FILE *restrict);
int fclose(FILE *);
int fflush(FILE *);
void setbuf(FILE *restrict, char *restrict);
int setvbuf(FILE *restrict, char *restrict, int, size_t);
size_t fread(void *restrict, size_t, size_t, FILE *restrict);
size_t fwrite(const void *restrict, size_t, size_t, FILE *restrict);
int fgetc(FILE *);
int getc(FILE *);
int getchar(void);
int ungetc(int, FILE *);
char *fgets(char *restrict, int, FILE *restrict);
int fputc(int, FILE *);
int putc(int, FILE *);
int putchar(int);
int fputs(const char *restrict, FILE *restrict);
int puts(const char *);
int feof(FILE *);
int ferror(FILE *);
void clearerr(FILE *);
long ftell(FILE *);
int fseek(FILE *, long, int);
int fgetpos(FILE *restrict, fpos_t *restrict);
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
int dprintf(int, const char *restrict, ...);
int vdprintf(int, const char *restrict, __builtin_va_list);
ssize_t getline(char **restrict, size_t *restrict, FILE *restrict);
ssize_t getdelim(char **restrict, size_t *restrict, int, FILE *restrict);
FILE *fmemopen(void *restrict, size_t, const char *restrict);
FILE *open_memstream(char **, size_t *);
#endif
#if __NPK_LFS64
#include <sys/types.h>
typedef fpos_t fpos64_t;
FILE *fopen64(const char *restrict, const char *restrict);
FILE *freopen64(const char *restrict, const char *restrict, FILE *restrict);
FILE *tmpfile64(void);
int fseeko64(FILE *, off64_t, int);
off64_t ftello64(FILE *);
int fgetpos64(FILE *restrict, fpos64_t *restrict);
int fsetpos64(FILE *, const fpos64_t *);
#endif
#endif
