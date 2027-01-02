#ifndef NPKLIBC_UCHAR_H
#define NPKLIBC_UCHAR_H
#include <bits/features.h>
#include <bits/size_t.h>
#include <bits/mbstate.h>

typedef unsigned short char16_t;
typedef unsigned int char32_t;
size_t mbrtoc16(char16_t *restrict, const char *restrict, size_t, mbstate_t *restrict);
size_t c16rtomb(char *restrict, char16_t, mbstate_t *restrict);
size_t mbrtoc32(char32_t *restrict, const char *restrict, size_t, mbstate_t *restrict);
size_t c32rtomb(char *restrict, char32_t, mbstate_t *restrict);
#if __NPK_C23
#define __STDC_VERSION_UCHAR_H__ 202311L
#endif
#if __NPK_C23 || __NPK_GNU
typedef unsigned char char8_t;
size_t mbrtoc8(char8_t *restrict, const char *restrict, size_t, mbstate_t *restrict);
size_t c8rtomb(char *restrict, char8_t, mbstate_t *restrict);
#endif
#endif
