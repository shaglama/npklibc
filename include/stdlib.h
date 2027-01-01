#ifndef NPKLIBC_STDLIB_H
#define NPKLIBC_STDLIB_H
#include <stddef.h>

size_t __npk_mb_cur_max(void);
#define MB_CUR_MAX (__npk_mb_cur_max())
int mblen(const char *, size_t);
int mbtowc(wchar_t *restrict, const char *restrict, size_t);
int wctomb(char *, wchar_t);
size_t mbstowcs(wchar_t *restrict, const char *restrict, size_t);
size_t wcstombs(char *restrict, const wchar_t *restrict, size_t);

#define RAND_MAX 2147483647
int rand(void);
void srand(unsigned int);
int abs(int);
long labs(long);
long long llabs(long long);
typedef struct { int quot, rem; } div_t;
typedef struct { long quot, rem; } ldiv_t;
typedef struct { long long quot, rem; } lldiv_t;
div_t div(int, int);
ldiv_t ldiv(long, long);
lldiv_t lldiv(long long, long long);
void qsort(void *, size_t, size_t, int (*)(const void *, const void *));
void *bsearch(const void *, const void *, size_t, size_t, int (*)(const void *, const void *));

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#if __STDC_VERSION__ > 201710L
#define strtol __npk_binary_long
#define strtoul __npk_binary_ulong
#define strtoll __npk_binary_strtoll
#define strtoull __npk_binary_strtoull
#endif
long strtol(const char *restrict, char **restrict, int);
unsigned long strtoul(const char *restrict, char **restrict, int);
long long strtoll(const char *restrict, char **restrict, int);
unsigned long long strtoull(const char *restrict, char **restrict, int);
int atoi(const char *);
long atol(const char *);
long long atoll(const char *);

char *getenv(const char *);
#if defined(_GNU_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 200112L)
int setenv(const char *, const char *, int);
int unsetenv(const char *);
#endif
#if defined(_GNU_SOURCE) || defined(_XOPEN_SOURCE)
int putenv(char *);
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE)
int clearenv(void);
#endif

void *malloc(size_t);
void free(void *);
void *calloc(size_t, size_t);
void *realloc(void *, size_t);
void *aligned_alloc(size_t, size_t);
#if defined(_GNU_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 200112L)
int posix_memalign(void **, size_t, size_t);
#endif

int atexit(void (*)(void));
int at_quick_exit(void (*)(void));
_Noreturn void exit(int);
_Noreturn void quick_exit(int);
_Noreturn void abort(void);
_Noreturn void _Exit(int);

#if defined(_GNU_SOURCE) || defined(_POSIX_C_SOURCE) || defined(_XOPEN_SOURCE)
int mkstemp(char *);
char *mkdtemp(char *);
#endif
#ifdef _GNU_SOURCE
int mkostemp(char *, int);
#endif
#if defined(_GNU_SOURCE) || defined(_XOPEN_SOURCE) || defined(_DEFAULT_SOURCE)
char *realpath(const char *restrict, char *restrict);
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || (defined(_XOPEN_SOURCE) && _XOPEN_SOURCE >= 600)
int posix_openpt(int);
int grantpt(int);
int unlockpt(int);
char *ptsname(int);
#endif
#if defined(_GNU_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 202405L) || (defined(_XOPEN_SOURCE) && _XOPEN_SOURCE >= 800)
int ptsname_r(int, char *, size_t);
#endif
int system(const char *);
double atof(const char *);
float strtof(const char *restrict, char **restrict);
double strtod(const char *restrict, char **restrict);
long double strtold(const char *restrict, char **restrict);
#ifdef _GNU_SOURCE
#include <bits/locale.h>
long strtol_l(const char *restrict, char **restrict, int, locale_t);
unsigned long strtoul_l(const char *restrict, char **restrict, int, locale_t);
long long strtoll_l(const char *restrict, char **restrict, int, locale_t);
unsigned long long strtoull_l(const char *restrict, char **restrict, int, locale_t);
float strtof_l(const char *restrict, char **restrict, locale_t);
double strtod_l(const char *restrict, char **restrict, locale_t);
long double strtold_l(const char *restrict, char **restrict, locale_t);
#endif
#endif
