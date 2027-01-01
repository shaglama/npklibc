#ifndef NPKLIBC_STRING_H
#define NPKLIBC_STRING_H
#include <bits/features.h>
#include <bits/size_t.h>
#include <bits/null.h>

void *memcpy(void *restrict, const void *restrict, size_t);
void *memmove(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
void *memchr(const void *, int, size_t);
#if __NPK_C23 || __NPK_DEFAULT || __NPK_POSIX_ANY
void *memccpy(void *restrict, const void *restrict, int, size_t);
#endif
#if __NPK_GNU
void *mempcpy(void *restrict, const void *restrict, size_t);
void *memrchr(const void *, int, size_t);
#endif
#if __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(700)
char *stpcpy(char *restrict, const char *restrict);
char *stpncpy(char *restrict, const char *restrict, size_t);
char *strsignal(int);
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
char *strcpy(char *restrict, const char *restrict);
char *strncpy(char *restrict, const char *restrict, size_t);
char *strcat(char *restrict, const char *restrict);
char *strncat(char *restrict, const char *restrict, size_t);
size_t strspn(const char *, const char *);
size_t strcspn(const char *, const char *);
char *strpbrk(const char *, const char *);
char *strstr(const char *, const char *);
char *strtok(char *restrict, const char *restrict);
#if __NPK_POSIX_ANY
char *strtok_r(char *restrict, const char *restrict, char **restrict);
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
size_t strxfrm(char *restrict, const char *restrict, size_t);
#if __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(700)
#include <bits/locale.h>
int strcoll_l(const char *, const char *, locale_t);
size_t strxfrm_l(char *restrict, const char *restrict, size_t, locale_t);
char *strerror_l(int, locale_t);
#endif
#if __NPK_DEFAULT
#include <strings.h>
#endif
#endif
