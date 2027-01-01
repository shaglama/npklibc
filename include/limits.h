#ifndef NPKLIBC_LIMITS_H
#define NPKLIBC_LIMITS_H
#define CHAR_BIT 8
#define SCHAR_MAX 127
#define SCHAR_MIN (-SCHAR_MAX - 1)
#define UCHAR_MAX 255
#ifdef __CHAR_UNSIGNED__
#define CHAR_MIN 0
#define CHAR_MAX UCHAR_MAX
#else
#define CHAR_MIN SCHAR_MIN
#define CHAR_MAX SCHAR_MAX
#endif
#define SHRT_MAX 32767
#define SHRT_MIN (-SHRT_MAX - 1)
#define USHRT_MAX 65535
#define INT_MAX 2147483647
#define INT_MIN (-INT_MAX - 1)
#define UINT_MAX 4294967295U
#define LONG_MAX 9223372036854775807L
#define LONG_MIN (-LONG_MAX - 1L)
#define ULONG_MAX 18446744073709551615UL
#define LLONG_MAX 9223372036854775807LL
#define LLONG_MIN (-LLONG_MAX - 1LL)
#define ULLONG_MAX 18446744073709551615ULL
#define MB_LEN_MAX 4
#if defined(_GNU_SOURCE) || defined(_POSIX_C_SOURCE)
#define SSIZE_MAX LONG_MAX
#endif
#if defined(_GNU_SOURCE) || defined(_POSIX_C_SOURCE) || defined(_XOPEN_SOURCE)
#if defined(_GNU_SOURCE) || _POSIX_C_SOURCE >= 199506L || _XOPEN_SOURCE >= 500
#include <bits/pthread.h>
#endif
#define SEM_VALUE_MAX INT_MAX
#define MQ_PRIO_MAX 32768
#define AIO_LISTIO_MAX 256
#define AIO_MAX 256
#define AIO_PRIO_DELTA_MAX 0
#define NAME_MAX 255
#define PATH_MAX 4096
#define PIPE_BUF 4096
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || defined(_POSIX_C_SOURCE) || defined(_XOPEN_SOURCE)
#define IOV_MAX 1024
#define _XOPEN_IOV_MAX 16
#endif
#endif
