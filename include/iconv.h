#ifndef NPKLIBC_ICONV_H
#define NPKLIBC_ICONV_H
#include <bits/size_t.h>

typedef void *iconv_t;
iconv_t iconv_open(const char *, const char *);
size_t iconv(iconv_t, char **restrict, size_t *restrict, char **restrict, size_t *restrict);
int iconv_close(iconv_t);
#endif
