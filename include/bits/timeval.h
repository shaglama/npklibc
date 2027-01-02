#ifndef NPKLIBC_TIMEVAL_H
#define NPKLIBC_TIMEVAL_H
#include <sys/types.h>
#include <bits/suseconds.h>
struct timeval { time_t tv_sec; suseconds_t tv_usec; };
#endif
