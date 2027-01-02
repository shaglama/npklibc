#ifndef NPKLIBC_STRING_H
#define NPKLIBC_STRING_H
#include <bits/features.h>
#include <bits/size_t.h>
#include <bits/null.h>
__NPK_BEGIN
#if __NPK_C23
#define __STDC_VERSION_STRING_H__ 202311L
#endif

void *memcpy(void *__restrict, const void *__restrict, size_t);
void *memmove(void *, const void *, size_t);
void *memset(void *, int, size_t);
#if __NPK_C23
void *memset_explicit(void *, int, size_t);
#endif
int memcmp(const void *, const void *, size_t);
void *memchr(const void *, int, size_t);
#if __NPK_C23
#define memchr(s, c, n) \
    _Generic((1 ? (s) : (void *)(int *)0), \
        const void *: (const void *)(memchr)((s), (c), (n)), \
        default: (memchr)((s), (c), (n)))
#endif
#if __NPK_C23 || __NPK_DEFAULT || __NPK_POSIX_ANY
void *memccpy(void *__restrict, const void *__restrict, int, size_t);
#endif
#if __NPK_GNU
void *mempcpy(void *__restrict, const void *__restrict, size_t);
void *memrchr(const void *, int, size_t);
int strverscmp(const char *, const char *);
#endif
#if __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(700)
char *stpcpy(char *__restrict, const char *__restrict);
char *stpncpy(char *__restrict, const char *__restrict, size_t);
char *strsignal(int);
#endif
#if __NPK_DEFAULT || __NPK_POSIX(202405L)
void *memmem(const void *, size_t, const void *, size_t);
size_t strlcpy(char *__restrict, const char *__restrict, size_t);
size_t strlcat(char *__restrict, const char *__restrict, size_t);
#endif
#if __NPK_GNU || __NPK_POSIX(202405L)
char *strchrnul(const char *, int);
#endif

char *strerror(int);
#if __NPK_GNU
char *strerror_r(int, char *, size_t);
#elif __NPK_HAS_POSIX || __NPK_HAS_XOPEN
#define strerror_r __xpg_strerror_r
int strerror_r(int, char *, size_t);
#endif
size_t strlen(const char *);
int strcmp(const char *, const char *);
int strncmp(const char *, const char *, size_t);
char *strchr(const char *, int);
char *strrchr(const char *, int);
char *strcpy(char *__restrict, const char *__restrict);
char *strncpy(char *__restrict, const char *__restrict, size_t);
char *strcat(char *__restrict, const char *__restrict);
char *strncat(char *__restrict, const char *__restrict, size_t);
size_t strspn(const char *, const char *);
size_t strcspn(const char *, const char *);
char *strpbrk(const char *, const char *);
char *strstr(const char *, const char *);
#if __NPK_C23
#define strchr(s, c) \
    _Generic((1 ? (s) : (void *)(int *)0), \
        const void *: (const char *)(strchr)((s), (c)), \
        default: (strchr)((s), (c)))
#define strrchr(s, c) \
    _Generic((1 ? (s) : (void *)(int *)0), \
        const void *: (const char *)(strrchr)((s), (c)), \
        default: (strrchr)((s), (c)))
#define strpbrk(s1, s2) \
    _Generic((1 ? (s1) : (void *)(int *)0), \
        const void *: (const char *)(strpbrk)((s1), (s2)), \
        default: (strpbrk)((s1), (s2)))
#define strstr(s1, s2) \
    _Generic((1 ? (s1) : (void *)(int *)0), \
        const void *: (const char *)(strstr)((s1), (s2)), \
        default: (strstr)((s1), (s2)))
#endif
char *strtok(char *__restrict, const char *__restrict);
#if __NPK_POSIX_ANY
char *strtok_r(char *__restrict, const char *__restrict, char **__restrict);
#endif
#if __NPK_C23 || __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(500)
char *strdup(const char *);
#endif
#if __NPK_C23 || __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(700)
char *strndup(const char *, size_t);
#endif
#if __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(700)
size_t strnlen(const char *, size_t);
#endif

int strcoll(const char *, const char *);
size_t strxfrm(char *__restrict, const char *__restrict, size_t);
#if __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(700)
#include <bits/locale.h>
int strcoll_l(const char *, const char *, locale_t);
size_t strxfrm_l(char *__restrict, const char *__restrict, size_t, locale_t);
char *strerror_l(int, locale_t);
#endif
#if __NPK_DEFAULT
#include <strings.h>
#endif
__NPK_END
#endif
