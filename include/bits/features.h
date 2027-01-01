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

#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE)
#define __NPK_DEFAULT 1
#else
#define __NPK_DEFAULT 0
#endif

#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || defined(_BSD_SOURCE)
#define __NPK_BSD 1
#else
#define __NPK_BSD 0
#endif

#if defined(_GNU_SOURCE) || defined(_LARGEFILE64_SOURCE)
#define __NPK_LFS64 1
#else
#define __NPK_LFS64 0
#endif

#if defined(_POSIX_C_SOURCE)
#define __NPK_POSIX_VER (_POSIX_C_SOURCE + 0L)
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

#define __NPK_POSIX(v) (__NPK_POSIX_VER >= (v))
#define __NPK_XOPEN(v) (__NPK_XOPEN_VER >= (v))
#define __NPK_POSIX_ANY (__NPK_GNU || __NPK_HAS_POSIX || __NPK_HAS_XOPEN)

#endif
