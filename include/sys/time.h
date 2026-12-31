#ifndef NPKLIBC_SYS_TIME_H
#define NPKLIBC_SYS_TIME_H
#include <bits/timeval.h>
#include <sys/select.h>
struct itimerval { struct timeval it_interval, it_value; };
#define ITIMER_REAL 0
#define ITIMER_VIRTUAL 1
#define ITIMER_PROF 2
int gettimeofday(struct timeval *restrict, void *restrict);
int utimes(const char *, const struct timeval [2]);
int getitimer(int, struct itimerval *);
int setitimer(int, const struct itimerval *restrict, struct itimerval *restrict);
#endif
