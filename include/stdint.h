#ifndef NPKLIBC_STDINT_H
#define NPKLIBC_STDINT_H
#include <limits.h>

typedef signed char int8_t;
typedef unsigned char uint8_t;
#define INT8_MIN SCHAR_MIN
#define INT8_MAX SCHAR_MAX
#define UINT8_MAX UCHAR_MAX
typedef signed char int_least8_t;
typedef unsigned char uint_least8_t;
#define INT_LEAST8_MIN SCHAR_MIN
#define INT_LEAST8_MAX SCHAR_MAX
#define UINT_LEAST8_MAX UCHAR_MAX
typedef signed char int_fast8_t;
typedef unsigned char uint_fast8_t;
#define INT_FAST8_MIN SCHAR_MIN
#define INT_FAST8_MAX SCHAR_MAX
#define UINT_FAST8_MAX UCHAR_MAX

typedef short int16_t;
typedef unsigned short uint16_t;
#define INT16_MIN SHRT_MIN
#define INT16_MAX SHRT_MAX
#define UINT16_MAX USHRT_MAX
typedef short int_least16_t;
typedef unsigned short uint_least16_t;
#define INT_LEAST16_MIN SHRT_MIN
#define INT_LEAST16_MAX SHRT_MAX
#define UINT_LEAST16_MAX USHRT_MAX
typedef short int_fast16_t;
typedef unsigned short uint_fast16_t;
#define INT_FAST16_MIN SHRT_MIN
#define INT_FAST16_MAX SHRT_MAX
#define UINT_FAST16_MAX USHRT_MAX

typedef int int32_t;
typedef unsigned int uint32_t;
#define INT32_MIN INT_MIN
#define INT32_MAX INT_MAX
#define UINT32_MAX UINT_MAX
typedef int int_least32_t;
typedef unsigned int uint_least32_t;
#define INT_LEAST32_MIN INT_MIN
#define INT_LEAST32_MAX INT_MAX
#define UINT_LEAST32_MAX UINT_MAX
typedef int int_fast32_t;
typedef unsigned int uint_fast32_t;
#define INT_FAST32_MIN INT_MIN
#define INT_FAST32_MAX INT_MAX
#define UINT_FAST32_MAX UINT_MAX

typedef long int64_t;
typedef unsigned long uint64_t;
#define INT64_MIN LONG_MIN
#define INT64_MAX LONG_MAX
#define UINT64_MAX ULONG_MAX
typedef long int_least64_t;
typedef unsigned long uint_least64_t;
#define INT_LEAST64_MIN LONG_MIN
#define INT_LEAST64_MAX LONG_MAX
#define UINT_LEAST64_MAX ULONG_MAX
typedef long int_fast64_t;
typedef unsigned long uint_fast64_t;
#define INT_FAST64_MIN LONG_MIN
#define INT_FAST64_MAX LONG_MAX
#define UINT_FAST64_MAX ULONG_MAX
typedef long intptr_t;
typedef unsigned long uintptr_t;
#define INTPTR_MIN LONG_MIN
#define INTPTR_MAX LONG_MAX
#define UINTPTR_MAX ULONG_MAX
typedef long intmax_t;
typedef unsigned long uintmax_t;
#define INTMAX_MIN LONG_MIN
#define INTMAX_MAX LONG_MAX
#define UINTMAX_MAX ULONG_MAX

#define PTRDIFF_MIN LONG_MIN
#define PTRDIFF_MAX LONG_MAX
#define SIZE_MAX ULONG_MAX
#define SIG_ATOMIC_MIN INT_MIN
#define SIG_ATOMIC_MAX INT_MAX
#define WCHAR_MIN INT_MIN
#define WCHAR_MAX INT_MAX
#define WINT_MIN 0U
#define WINT_MAX UINT_MAX

#define INT8_C(x) x
#define INT16_C(x) x
#define INT32_C(x) x
#define INT64_C(x) x##L
#define INTMAX_C(x) x##L
#define UINT8_C(x) x
#define UINT16_C(x) x
#define UINT32_C(x) x##U
#define UINT64_C(x) x##UL
#define UINTMAX_C(x) x##UL
#endif
