#include <stddef.h>
#include <limits.h>
#include <errno.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(long) == 8 && sizeof(void *) == 8 && sizeof(int) == 4, "LP64");
_Static_assert(sizeof(size_t) == 8 && (size_t)-1 > 0, "size_t");
_Static_assert(sizeof(ssize_t) == 8 && (ssize_t)-1 < 0, "ssize_t");
_Static_assert(sizeof(ptrdiff_t) == 8 && (ptrdiff_t)-1 < 0, "ptrdiff_t");
struct pair { char a; void *b; };
_Static_assert(offsetof(struct pair, b) == 8, "pointer alignment");

#include <stdio.h>
_Static_assert(sizeof(fpos_t)==16 && offsetof(fpos_t,__state)==8, "stream position");
#include <wchar.h>
#include <wctype.h>
#include <uchar.h>
_Static_assert(sizeof(wchar_t)==4 && WCHAR_MIN==INT_MIN && WCHAR_MAX==INT_MAX, "signed wchar_t");
_Static_assert(sizeof(wint_t)==4 && WEOF==UINT_MAX && (wint_t)-1>0, "unsigned wint_t");
_Static_assert(sizeof(wctype_t)==8 && sizeof(wctrans_t)==8, "wide descriptors");
_Static_assert(sizeof(mbstate_t)==8 && _Alignof(mbstate_t)==4, "conversion state");
_Static_assert(sizeof(char16_t)==2 && sizeof(char32_t)==4, "Unicode units");
