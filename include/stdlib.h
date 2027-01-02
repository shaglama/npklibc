#ifndef NPKLIBC_STDLIB_H
#define NPKLIBC_STDLIB_H
#include <bits/features.h>
#include <bits/size_t.h>
#include <bits/wchar_t.h>
#include <bits/null.h>
__NPK_BEGIN
#if __NPK_C23
#define __STDC_VERSION_STDLIB_H__ 202311L
#include <bits/once.h>
#endif
#if __NPK_POSIX_ANY
#include <bits/wait_status.h>
#endif
#if __NPK_GNU || __NPK_POSIX(202405L)
#include <bits/open_flags.h>
#endif

size_t __npk_mb_cur_max(void);
#define MB_CUR_MAX (__npk_mb_cur_max())
int mblen(const char *, size_t);
int mbtowc(wchar_t *__restrict, const char *__restrict, size_t);
int wctomb(char *, wchar_t);
size_t mbstowcs(wchar_t *__restrict, const char *__restrict, size_t);
size_t wcstombs(char *__restrict, const wchar_t *__restrict, size_t);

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
#if __NPK_GNU || __NPK_POSIX(202405L)
void qsort_r(void *, size_t, size_t, int (*)(const void *, const void *, void *), void *);
#endif
void *bsearch(const void *, const void *, size_t, size_t, int (*)(const void *, const void *));
#if __NPK_C23
#define bsearch(k, b, n, s, c) \
    _Generic((1 ? (b) : (void *)(int *)0), \
        const void *: (const void *)(bsearch)((k), (b), (n), (s), (c)), \
        default: (bsearch)((k), (b), (n), (s), (c)))
#endif

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#if __NPK_C2X
#define strtol __npk_binary_long
#define strtoul __npk_binary_ulong
#define strtoll __npk_binary_strtoll
#define strtoull __npk_binary_strtoull
#endif
long strtol(const char *__restrict, char **__restrict, int);
unsigned long strtoul(const char *__restrict, char **__restrict, int);
long long strtoll(const char *__restrict, char **__restrict, int);
unsigned long long strtoull(const char *__restrict, char **__restrict, int);
int atoi(const char *);
long atol(const char *);
long long atoll(const char *);

char *getenv(const char *);
#if __NPK_GNU || __NPK_POSIX(202405L)
char *secure_getenv(const char *);
#endif
#if __NPK_GNU || __NPK_POSIX(200112L) || __NPK_XOPEN(600)
int setenv(const char *, const char *, int);
int unsetenv(const char *);
#endif
#if __NPK_DEFAULT || __NPK_HAS_XOPEN
int putenv(char *);
#endif
#if __NPK_DEFAULT
int clearenv(void);
#endif

void *malloc(size_t);
void free(void *);
#if __NPK_C23
void free_sized(void *, size_t);
void free_aligned_sized(void *, size_t, size_t);
size_t memalignment(const void *);
#endif
void *calloc(size_t, size_t);
void *realloc(void *, size_t);
#if __NPK_DEFAULT || __NPK_POSIX(202405L)
void *reallocarray(void *, size_t, size_t);
#endif
void *aligned_alloc(size_t, size_t);
#if __NPK_GNU || __NPK_POSIX(200112L) || __NPK_XOPEN(600)
int posix_memalign(void **, size_t, size_t);
#endif

int atexit(void (*)(void));
int at_quick_exit(void (*)(void));
__NPK_NORETURN void exit(int);
__NPK_NORETURN void quick_exit(int);
__NPK_NORETURN void abort(void);
__NPK_NORETURN void _Exit(int);

#if __NPK_GNU || __NPK_DEFAULT || __NPK_POSIX(200112L) || __NPK_HAS_XOPEN
int mkstemp(char *);
#endif
#if __NPK_GNU || __NPK_DEFAULT || __NPK_POSIX(200809L) || __NPK_XOPEN(700)
char *mkdtemp(char *);
#endif
#if __NPK_GNU || __NPK_POSIX(202405L)
int mkostemp(char *, int);
#endif
#if __NPK_DEFAULT || __NPK_HAS_XOPEN
char *realpath(const char *__restrict, char *__restrict);
#endif
#if __NPK_DEFAULT || __NPK_XOPEN(600)
int posix_openpt(int);
int grantpt(int);
int unlockpt(int);
char *ptsname(int);
#endif
#if __NPK_GNU || __NPK_POSIX(202405L) || __NPK_XOPEN(800)
int ptsname_r(int, char *, size_t);
#endif
int system(const char *);
#if __NPK_GNU || __NPK_POSIX(200809L) || __NPK_HAS_XOPEN
int getsubopt(char **__restrict, char *const *__restrict, char **__restrict);
#endif
#if __NPK_DEFAULT || __NPK_HAS_XOPEN
long random(void);
void srandom(unsigned);
char *initstate(unsigned, char *, size_t);
char *setstate(char *);
double drand48(void);
double erand48(unsigned short [3]);
long lrand48(void);
long nrand48(unsigned short [3]);
long mrand48(void);
long jrand48(unsigned short [3]);
void srand48(long);
unsigned short *seed48(unsigned short [3]);
void lcong48(unsigned short [7]);
long a64l(const char *);
char *l64a(long);
#endif
#if __NPK_DEFAULT || __NPK_POSIX_ANY
int rand_r(unsigned *);
#endif
double atof(const char *);
float strtof(const char *__restrict, char **__restrict);
double strtod(const char *__restrict, char **__restrict);
long double strtold(const char *__restrict, char **__restrict);
#if __NPK_C23
int strfromf(char *__restrict, size_t, const char *__restrict, float);
int strfromd(char *__restrict, size_t, const char *__restrict, double);
int strfroml(char *__restrict, size_t, const char *__restrict, long double);
#endif
#if __NPK_GNU
#include <bits/locale.h>
long strtol_l(const char *__restrict, char **__restrict, int, locale_t);
unsigned long strtoul_l(const char *__restrict, char **__restrict, int, locale_t);
long long strtoll_l(const char *__restrict, char **__restrict, int, locale_t);
unsigned long long strtoull_l(const char *__restrict, char **__restrict, int, locale_t);
float strtof_l(const char *__restrict, char **__restrict, locale_t);
double strtod_l(const char *__restrict, char **__restrict, locale_t);
long double strtold_l(const char *__restrict, char **__restrict, locale_t);
#endif
__NPK_END
#endif
