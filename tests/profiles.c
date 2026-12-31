#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <sys/mman.h>
#include <unistd.h>

/* These incompatible declarations should only compile when names are hidden. */
#ifndef _GNU_SOURCE
int clearenv, getpagesize, putenv;
#ifdef MAP_ANONYMOUS
#error anonymous mapping leaked
#endif
#else
_Static_assert(MAP_ANONYMOUS == 32, "Linux mapping flag");
_Static_assert(sizeof(&clearenv) && sizeof(&getpagesize) && sizeof(&putenv), "extensions");
#endif

#if !defined(_GNU_SOURCE) && !defined(_POSIX_C_SOURCE)
int setenv, unsetenv, posix_memalign, strdup, strndup, strnlen, strtok_r;
#ifdef SSIZE_MAX
#error POSIX limit leaked
#endif
#else
_Static_assert(SSIZE_MAX == LONG_MAX, "LP64");
_Static_assert(sizeof(&setenv) && sizeof(&unsetenv) && sizeof(&posix_memalign), "POSIX allocation");
_Static_assert(sizeof(&strdup) && sizeof(&strndup) && sizeof(&strnlen) && sizeof(&strtok_r), "POSIX strings");
#endif
