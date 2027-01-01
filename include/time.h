#ifndef NPKLIBC_TIME_H
#define NPKLIBC_TIME_H
#include <stddef.h>
#include <bits/timespec.h>
#include <bits/clock.h>
#define CLOCKS_PER_SEC 1000000L
#define TIME_UTC 1
struct tm {
    int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year;
    int tm_wday, tm_yday, tm_isdst;
    long tm_gmtoff;
    const char *tm_zone;
};
clock_t clock(void);
int timespec_get(struct timespec *, int);
time_t time(time_t *);
double difftime(time_t, time_t);
time_t mktime(struct tm *);
struct tm *gmtime(const time_t *);
struct tm *localtime(const time_t *);
char *asctime(const struct tm *);
char *ctime(const time_t *);
size_t strftime(char *restrict, size_t, const char *restrict, const struct tm *restrict);
#if defined(_GNU_SOURCE) || defined(_POSIX_C_SOURCE) || defined(_XOPEN_SOURCE) || __STDC_VERSION__ >= 202311L
struct tm *gmtime_r(const time_t *restrict, struct tm *restrict);
struct tm *localtime_r(const time_t *restrict, struct tm *restrict);
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || __STDC_VERSION__ >= 202311L
time_t timegm(struct tm *);
#endif
#if defined(_GNU_SOURCE) || defined(_XOPEN_SOURCE)
char *strptime(const char *restrict, const char *restrict, struct tm *restrict);
#endif
#if defined(_GNU_SOURCE) || defined(_POSIX_C_SOURCE) || defined(_XOPEN_SOURCE)
typedef int clockid_t;
#define CLOCK_REALTIME 0
#define CLOCK_MONOTONIC 1
#define CLOCK_PROCESS_CPUTIME_ID 2
#define CLOCK_THREAD_CPUTIME_ID 3
#define CLOCK_MONOTONIC_RAW 4
#define CLOCK_BOOTTIME 7
#define TIMER_ABSTIME 1
int clock_gettime(clockid_t, struct timespec *);
int clock_getres(clockid_t, struct timespec *);
int clock_nanosleep(clockid_t, int, const struct timespec *, struct timespec *);
int nanosleep(const struct timespec *, struct timespec *);
char *asctime_r(const struct tm *restrict, char *restrict);
char *ctime_r(const time_t *, char *);
void tzset(void);
#endif
#if defined(_GNU_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 200809L) || (defined(_XOPEN_SOURCE) && _XOPEN_SOURCE >= 700)
#include <bits/locale.h>
size_t strftime_l(char *restrict, size_t, const char *restrict, const struct tm *restrict, locale_t);
#ifdef _GNU_SOURCE
char *strptime_l(const char *restrict, const char *restrict, struct tm *restrict, locale_t);
#endif
#endif
#endif
