#ifndef NPKLIBC_ICONV_H
#define NPKLIBC_ICONV_H
#include <bits/size_t.h>
#include <bits/features.h>
__NPK_BEGIN

typedef void *iconv_t;
iconv_t iconv_open(const char *, const char *);
size_t iconv(iconv_t, char **__restrict, size_t *__restrict, char **__restrict, size_t *__restrict);
int iconv_close(iconv_t);
__NPK_END
#endif
