#ifndef NPKLIBC_STDIO_H
#define NPKLIBC_STDIO_H
#include <stddef.h>
#include <bits/seek.h>

int remove(const char *);
int rename(const char *, const char *);
#if defined(_GNU_SOURCE) || defined(_POSIX_C_SOURCE)
int renameat(int, const char *, int, const char *);
#endif
#endif
