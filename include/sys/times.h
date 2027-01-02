#ifndef NPKLIBC_SYS_TIMES_H
#define NPKLIBC_SYS_TIMES_H
#include <bits/clock.h>
#include <bits/features.h>
__NPK_BEGIN
struct tms {
    clock_t tms_utime;
    clock_t tms_stime;
    clock_t tms_cutime;
    clock_t tms_cstime;
};
clock_t times(struct tms *);
__NPK_END
#endif
