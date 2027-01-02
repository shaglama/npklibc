#ifndef NPKLIBC_TIME_H
#define NPKLIBC_TIME_H
#include <bits/features.h>
#include <bits/size_t.h>
#include <bits/null.h>
#include <bits/timespec.h>
#include <bits/clock.h>
__NPK_BEGIN
#define CLOCKS_PER_SEC 1000000L
#define TIME_UTC 1
#if __NPK_C23
#define __STDC_VERSION_TIME_H__ 202311L
#define TIME_MONOTONIC 2
#define TIME_ACTIVE 3
#define TIME_THREAD_ACTIVE 4
#endif
struct tm {
    int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year;
    int tm_wday, tm_yday, tm_isdst;
#if __NPK_POSIX_ANY || __NPK_DEFAULT
    long tm_gmtoff;
    const char *tm_zone;
#else
    long __tm_gmtoff;
    const char *__tm_zone;
#endif
};
clock_t clock(void);
int timespec_get(struct timespec *, int);
#if __NPK_C23
int timespec_getres(struct timespec *, int);
#endif
time_t time(time_t *);
double difftime(time_t, time_t);
time_t mktime(struct tm *);
struct tm *gmtime(const time_t *);
struct tm *localtime(const time_t *);
char *asctime(const struct tm *);
char *ctime(const time_t *);
size_t strftime(char *__restrict, size_t, const char *__restrict, const struct tm *__restrict);
#if __NPK_POSIX_ANY || __NPK_C23
struct tm *gmtime_r(const time_t *__restrict, struct tm *__restrict);
struct tm *localtime_r(const time_t *__restrict, struct tm *__restrict);
#endif
#if __NPK_DEFAULT || __NPK_C23
time_t timegm(struct tm *);
#endif
#if __NPK_GNU || __NPK_HAS_XOPEN
char *strptime(const char *__restrict, const char *__restrict, struct tm *__restrict);
#endif
#if __NPK_POSIX_ANY
#include <bits/clockid.h>
#include <bits/pid.h>
#include <bits/sigevent.h>
#define CLOCK_REALTIME 0
#define CLOCK_MONOTONIC 1
#define CLOCK_PROCESS_CPUTIME_ID 2
#define CLOCK_THREAD_CPUTIME_ID 3
#define CLOCK_MONOTONIC_RAW 4
#define CLOCK_BOOTTIME 7
#define TIMER_ABSTIME 1
struct itimerspec { struct timespec it_interval, it_value; };
extern char *tzname[2];
int clock_gettime(clockid_t, struct timespec *);
int clock_getres(clockid_t, struct timespec *);
int clock_settime(clockid_t, const struct timespec *);
int clock_getcpuclockid(pid_t, clockid_t *);
int clock_nanosleep(clockid_t, int, const struct timespec *, struct timespec *);
int nanosleep(const struct timespec *, struct timespec *);
char *asctime_r(const struct tm *__restrict, char *__restrict);
char *ctime_r(const time_t *, char *);
void tzset(void);
int timer_create(clockid_t, struct sigevent *__restrict, timer_t *__restrict);
int timer_delete(timer_t);
int timer_settime(timer_t, int, const struct itimerspec *__restrict, struct itimerspec *__restrict);
int timer_gettime(timer_t, struct itimerspec *);
int timer_getoverrun(timer_t);
#endif
#if __NPK_DEFAULT || __NPK_HAS_XOPEN
extern long timezone;
extern int daylight;
extern int getdate_err;
struct tm *getdate(const char *);
#endif
#if __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(700)
#include <bits/locale.h>
size_t strftime_l(char *__restrict, size_t, const char *__restrict, const struct tm *__restrict, locale_t);
#if __NPK_GNU
char *strptime_l(const char *__restrict, const char *__restrict, struct tm *__restrict, locale_t);
#endif
#endif
__NPK_END
#endif
