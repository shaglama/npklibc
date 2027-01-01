#ifndef NPKLIBC_STRING_H
#define NPKLIBC_STRING_H
#include <stddef.h>

void *memcpy(void *restrict, const void *restrict, size_t);
void *memmove(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
void *memchr(const void *, int, size_t);
#if __STDC_VERSION__ >= 202311L || defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || defined(_POSIX_C_SOURCE) || defined(_XOPEN_SOURCE)
void *memccpy(void *restrict, const void *restrict, int, size_t);
#endif
#ifdef _GNU_SOURCE
void *mempcpy(void *restrict, const void *restrict, size_t);
void *memrchr(const void *, int, size_t);
#endif
#if defined(_GNU_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 200809L) || (defined(_XOPEN_SOURCE) && _XOPEN_SOURCE >= 700)
char *stpcpy(char *restrict, const char *restrict);
char *stpncpy(char *restrict, const char *restrict, size_t);
char *strsignal(int);
#endif
#if defined(_GNU_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 202405L)
char *strchrnul(const char *, int);
#endif

char *strerror(int);
#if defined(_GNU_SOURCE)
char *strerror_r(int, char *, size_t);
#elif defined(_POSIX_C_SOURCE) || defined(_XOPEN_SOURCE)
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
#if defined(_GNU_SOURCE) || defined(_POSIX_C_SOURCE)
char *strtok_r(char *restrict, const char *restrict, char **restrict);
#endif
#if __STDC_VERSION__ >= 202311L || defined(_GNU_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 200809L)
char *strdup(const char *);
char *strndup(const char *, size_t);
#endif
#if defined(_GNU_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 200809L)
size_t strnlen(const char *, size_t);
#endif

int strcoll(const char *, const char *);
size_t strxfrm(char *restrict, const char *restrict, size_t);
#if defined(_GNU_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 200809L) || (defined(_XOPEN_SOURCE) && _XOPEN_SOURCE >= 700)
#include <bits/locale.h>
int strcoll_l(const char *, const char *, locale_t);
size_t strxfrm_l(char *restrict, const char *restrict, size_t, locale_t);
char *strerror_l(int, locale_t);
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE)
#include <strings.h>
#endif
#endif
