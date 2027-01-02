#ifndef NPKLIBC_BITS_FEATURES_H
#define NPKLIBC_BITS_FEATURES_H

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L
#define __NPK_C23 1
#else
#define __NPK_C23 0
#endif

#if defined(__STDC_VERSION__) && __STDC_VERSION__ > 201710L
#define __NPK_C2X 1
#else
#define __NPK_C2X 0
#endif

#if defined(_GNU_SOURCE)
#define __NPK_GNU 1
#else
#define __NPK_GNU 0
#endif

/* The default interfaces are POSIX.1-2008 and common extensions. As in
   glibc and musl, a program gets them without any macro unless it asks
   the compiler for strict ISO C. */
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || defined(_BSD_SOURCE) || \
    (!defined(__STRICT_ANSI__) && !defined(_POSIX_SOURCE) && !defined(_POSIX_C_SOURCE) && !defined(_XOPEN_SOURCE))
#define __NPK_DEFAULT 1
#else
#define __NPK_DEFAULT 0
#endif

#if defined(_GNU_SOURCE) || defined(_LARGEFILE64_SOURCE)
#define __NPK_LFS64 1
#else
#define __NPK_LFS64 0
#endif

#if defined(_POSIX_C_SOURCE)
#define __NPK_POSIX_VER (_POSIX_C_SOURCE + 0L)
#define __NPK_HAS_POSIX 1
#elif defined(_POSIX_SOURCE)
#define __NPK_POSIX_VER 1L
#define __NPK_HAS_POSIX 1
#else
#define __NPK_POSIX_VER 0L
#define __NPK_HAS_POSIX 0
#endif

#if defined(_XOPEN_SOURCE)
#define __NPK_XOPEN_VER (_XOPEN_SOURCE + 0)
#define __NPK_HAS_XOPEN 1
#else
#define __NPK_XOPEN_VER 0
#define __NPK_HAS_XOPEN 0
#endif

/* _XOPEN_SOURCE selects the matching POSIX.1 issue as well. */
#if __NPK_XOPEN_VER >= 800
#define __NPK_XOPEN_POSIX 202405L
#elif __NPK_XOPEN_VER >= 700
#define __NPK_XOPEN_POSIX 200809L
#elif __NPK_XOPEN_VER >= 600
#define __NPK_XOPEN_POSIX 200112L
#elif __NPK_XOPEN_VER >= 500
#define __NPK_XOPEN_POSIX 199506L
#else
#define __NPK_XOPEN_POSIX 0L
#endif
#define __NPK_POSIX(v) (__NPK_POSIX_VER >= (v) || __NPK_XOPEN_POSIX >= (v) || (__NPK_DEFAULT && 200809L >= (v)))
#define __NPK_XOPEN(v) (__NPK_XOPEN_VER >= (v))
#define __NPK_POSIX_ANY (__NPK_DEFAULT || __NPK_HAS_POSIX || __NPK_HAS_XOPEN)

/* C and C++ programs share the declarations. */
#ifdef __cplusplus
#define __NPK_BEGIN extern "C" {
#define __NPK_END }
#define __NPK_NORETURN [[noreturn]]
#define __NPK_BOOL bool
#else
#define __NPK_BEGIN
#define __NPK_END
#define __NPK_NORETURN _Noreturn
#define __NPK_BOOL _Bool
#endif

#endif
