#ifndef NPKLIBC_STDLIB_H
#define NPKLIBC_STDLIB_H
#include <stddef.h>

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

_Noreturn void _Exit(int);

#endif
