#ifndef NPKLIBC_TIMEVAL_H
#define NPKLIBC_TIMEVAL_H
#include <sys/types.h>
typedef long suseconds_t;
struct timeval { time_t tv_sec; suseconds_t tv_usec; };
#endif
