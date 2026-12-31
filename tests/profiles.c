#include <time.h>
#include <signal.h>
#include <setjmp.h>
#include <stdlib.h>
#include <stdio.h>
#include <fcntl.h>
#include <string.h>
#include <limits.h>
#include <sys/mman.h>
#include <unistd.h>

/* These incompatible declarations should only compile when names are hidden. */
#ifndef _GNU_SOURCE
int asprintf, vasprintf, timegm, strptime, execvpe;
int clearenv, getpagesize, putenv, pipe2, dup3, mkostemp;
#ifdef MAP_ANONYMOUS
#error anonymous mapping leaked
#endif
#else
_Static_assert(sizeof(&asprintf) && sizeof(&vasprintf), "allocated formatting");
_Static_assert(MAP_ANONYMOUS == 32, "Linux mapping flag");
_Static_assert(sizeof(&clearenv) && sizeof(&getpagesize) && sizeof(&putenv), "extensions");
#endif

#if !defined(_GNU_SOURCE) && !defined(_POSIX_C_SOURCE)
int dprintf, vdprintf, strerror_r, popen, pclose, sigaction, sigprocmask, localtime_r, clock_gettime;
int fdopen, fileno, getdelim, getline, fmemopen, open_memstream, mkstemp, mkdtemp;
int setenv, unsetenv, posix_memalign, strdup, strndup, strnlen, strtok_r;
#ifdef SSIZE_MAX
#error POSIX limit leaked
#endif
#else
_Static_assert(sizeof(&dprintf) && sizeof(&vdprintf), "descriptor formatting");
_Static_assert(sizeof(&fdopen) && sizeof(&fileno) && sizeof(&getline) && sizeof(&getdelim), "stream I/O");
_Static_assert(sizeof(&fmemopen) && sizeof(&open_memstream), "memory streams");
_Static_assert(SSIZE_MAX == LONG_MAX, "LP64");
_Static_assert(sizeof(&setenv) && sizeof(&unsetenv) && sizeof(&posix_memalign), "POSIX allocation");
_Static_assert(sizeof(&strdup) && sizeof(&strndup) && sizeof(&strnlen) && sizeof(&strtok_r), "POSIX strings");
#endif
