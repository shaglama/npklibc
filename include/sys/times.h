#ifndef NPKLIBC_SYS_TIMES_H
#define NPKLIBC_SYS_TIMES_H
#include <bits/clock.h>
struct tms {
    clock_t tms_utime;
    clock_t tms_stime;
    clock_t tms_cutime;
    clock_t tms_cstime;
};
clock_t times(struct tms *);
#endif
