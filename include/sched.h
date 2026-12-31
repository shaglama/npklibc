#ifndef NPKLIBC_SCHED_H
#define NPKLIBC_SCHED_H
#include <sys/types.h>
#define SCHED_OTHER 0
#define SCHED_FIFO 1
#define SCHED_RR 2
int sched_yield(void);
struct sched_param { int sched_priority; };
#endif
