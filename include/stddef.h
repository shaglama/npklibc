#ifndef NPKLIBC_STDDEF_H
#define NPKLIBC_STDDEF_H
#include <bits/size_t.h>
#include <bits/wchar_t.h>
#include <bits/null.h>

typedef __PTRDIFF_TYPE__ ptrdiff_t;
typedef struct { long long __integer; long double __floating; } max_align_t;
#define offsetof(type, member) __builtin_offsetof(type, member)

#endif
