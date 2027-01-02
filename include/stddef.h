#ifndef NPKLIBC_STDDEF_H
#define NPKLIBC_STDDEF_H
#include <bits/features.h>
#include <bits/size_t.h>
#include <bits/wchar_t.h>
#include <bits/null.h>

typedef __PTRDIFF_TYPE__ ptrdiff_t;
typedef struct { long long __integer; long double __floating; } max_align_t;
#define offsetof(type, member) __builtin_offsetof(type, member)
#if __NPK_C23
#define __STDC_VERSION_STDDEF_H__ 202311L
typedef typeof(nullptr) nullptr_t;
#define unreachable() (__builtin_unreachable())
#endif
#if defined(__cplusplus) && __cplusplus >= 201103L
typedef decltype(nullptr) nullptr_t;
#endif

#endif
