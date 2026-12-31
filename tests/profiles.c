#include <ctype.h>
#include <uchar.h>
#include <wchar.h>
#include <wctype.h>
#include <langinfo.h>
#include <locale.h>
#include <strings.h>
#include <time.h>
#include <signal.h>
#include <setjmp.h>
#include <stdlib.h>
#include <stdio.h>
#include <fcntl.h>
#include <string.h>
#include <limits.h>
#if !defined(_POSIX_C_SOURCE) && !defined(_GNU_SOURCE) && defined(PTHREAD_KEYS_MAX)
#error pthread limits leaked
#endif
#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>

/* These incompatible declarations should only compile when names are hidden. */
#ifndef _GNU_SOURCE
int pthread_getattr_np;
int asprintf, vasprintf, timegm, strptime, execvpe;
int wcstol_l, wcstoll_l, wcstoul_l, wcstoull_l, wcstof_l, wcstod_l, wcstold_l;
int wmempcpy, wcschrnul, wcswcs;
#if __STDC_VERSION__ < 202311L
int char8_t, c8rtomb, mbrtoc8;
#endif
int strptime_l, strtol_l, strtoul_l, strtoll_l, strtoull_l, strtof_l, strtod_l, strtold_l;
#ifdef NL_LOCALE_NAME
#error GNU locale names leaked
#endif
int clearenv, getpagesize, putenv, pipe2, dup3, mkostemp;
#ifdef MAP_ANONYMOUS
#error anonymous mapping leaked
#endif
#else
_Static_assert(sizeof(&pthread_getattr_np) && sizeof(pthread_attr_t)==40, "thread attributes");
_Static_assert(sizeof(char8_t)==1 && sizeof(&c8rtomb) && sizeof(&mbrtoc8), "UTF-8 units");
_Static_assert(sizeof(&wcwidth) && sizeof(&wmempcpy) && sizeof(&wcschrnul), "wide extensions");
_Static_assert(sizeof(&wcstol_l) && sizeof(&wcstold_l), "wide numeric locale calls");
_Static_assert(sizeof(&strptime_l) && sizeof(&strtod_l) && sizeof(&strtoul_l), "GNU locale calls");
_Static_assert(sizeof(&asprintf) && sizeof(&vasprintf), "allocated formatting");
_Static_assert(MAP_ANONYMOUS == 32, "Linux mapping flag");
_Static_assert(sizeof(&clearenv) && sizeof(&getpagesize) && sizeof(&putenv), "extensions");
#endif

#if !defined(_GNU_SOURCE) && !defined(_POSIX_C_SOURCE)
int flockfile, ftrylockfile, funlockfile, getc_unlocked, getchar_unlocked, putc_unlocked, putchar_unlocked;
int open_wmemstream, wcsftime_l;
int mbsnrtowcs, wcsnrtombs, wcsdup, wcsnlen, wcpcpy, wcpncpy, wcscasecmp, wcsncasecmp;
int iswalpha_l, wctype_l, towlower_l, towctrans_l, wcscoll_l, wcsxfrm_l;
int locale_t, newlocale, duplocale, freelocale, uselocale, nl_langinfo_l;
int strcoll_l, strxfrm_l, strcasecmp_l, strncasecmp_l, strerror_l, strftime_l, isalpha_l, toupper_l;
#if defined(LC_ALL_MASK) || defined(LC_MESSAGES) || defined(LC_GLOBAL_LOCALE)
#error POSIX locale names leaked
#endif
int dprintf, vdprintf, strerror_r, popen, pclose, sigaction, sigprocmask, localtime_r, clock_gettime;
int fdopen, fileno, getdelim, getline, fmemopen, open_memstream, mkstemp, mkdtemp;
int setenv, unsetenv, posix_memalign, strdup, strndup, strnlen, strtok_r;
#ifdef SSIZE_MAX
#error POSIX limit leaked
#endif
#else
_Static_assert(sizeof(&flockfile) && sizeof(&ftrylockfile) && sizeof(&funlockfile), "stream locks");
_Static_assert(sizeof(&getc_unlocked) && sizeof(&getchar_unlocked) && sizeof(&putc_unlocked) && sizeof(&putchar_unlocked), "unlocked I/O");
_Static_assert(sizeof(&wcsftime_l) && sizeof(&wcsdup) && sizeof(&mbsnrtowcs) && sizeof(&wcsnrtombs), "POSIX wide strings");
_Static_assert(sizeof(&iswalpha_l) && sizeof(&towctrans_l) && sizeof(&wcscoll_l), "wide locale calls");
_Static_assert(sizeof(locale_t)==8 && sizeof(&uselocale) && sizeof(&newlocale), "locale objects");
_Static_assert(sizeof(&strcoll_l) && sizeof(&strftime_l) && sizeof(&isalpha_l), "locale operations");
_Static_assert(sizeof(&dprintf) && sizeof(&vdprintf), "descriptor formatting");
_Static_assert(sizeof(&fdopen) && sizeof(&fileno) && sizeof(&getline) && sizeof(&getdelim), "stream I/O");
_Static_assert(sizeof(&fmemopen) && sizeof(&open_memstream) && sizeof(&open_wmemstream), "memory streams");
_Static_assert(SSIZE_MAX == LONG_MAX, "LP64");
_Static_assert(sizeof(&setenv) && sizeof(&unsetenv) && sizeof(&posix_memalign), "POSIX allocation");
_Static_assert(sizeof(&strdup) && sizeof(&strndup) && sizeof(&strnlen) && sizeof(&strtok_r), "POSIX strings");
#endif
