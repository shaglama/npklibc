#ifndef NPKLIBC_UCHAR_H
#define NPKLIBC_UCHAR_H
#include <bits/features.h>
#include <bits/size_t.h>
#include <bits/mbstate.h>
__NPK_BEGIN

#if !defined(__cplusplus) || __cplusplus < 201103L
typedef unsigned short char16_t;
typedef unsigned int char32_t;
#endif
size_t mbrtoc16(char16_t *__restrict, const char *__restrict, size_t, mbstate_t *__restrict);
size_t c16rtomb(char *__restrict, char16_t, mbstate_t *__restrict);
size_t mbrtoc32(char32_t *__restrict, const char *__restrict, size_t, mbstate_t *__restrict);
size_t c32rtomb(char *__restrict, char32_t, mbstate_t *__restrict);
#if __NPK_C23
#define __STDC_VERSION_UCHAR_H__ 202311L
#endif
/* In C++ the type is a keyword from C++20 on and absent before. */
#if (__NPK_C23 || __NPK_GNU) && (!defined(__cplusplus) || defined(__cpp_char8_t))
#ifndef __cplusplus
typedef unsigned char char8_t;
#endif
size_t mbrtoc8(char8_t *__restrict, const char *__restrict, size_t, mbstate_t *__restrict);
size_t c8rtomb(char *__restrict, char8_t, mbstate_t *__restrict);
#endif
__NPK_END
#endif
