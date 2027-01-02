#ifndef NPKLIBC_SCHED_H
#define NPKLIBC_SCHED_H
#include <sys/types.h>
#include <bits/timespec.h>
#include <bits/features.h>
__NPK_BEGIN
#define SCHED_OTHER 0
#define SCHED_FIFO 1
#define SCHED_RR 2
int sched_yield(void);
struct sched_param { int sched_priority; };
int sched_setparam(pid_t, const struct sched_param *);
int sched_getparam(pid_t, struct sched_param *);
int sched_setscheduler(pid_t, int, const struct sched_param *);
int sched_getscheduler(pid_t);
int sched_get_priority_max(int);
int sched_get_priority_min(int);
int sched_rr_get_interval(pid_t, struct timespec *);

#if __NPK_GNU
#define SCHED_BATCH 3
#define SCHED_IDLE 5
#define SCHED_DEADLINE 6
#define SCHED_RESET_ON_FORK 0x40000000
#define CPU_SETSIZE 1024
typedef struct { unsigned long __bits[CPU_SETSIZE / 64]; } cpu_set_t;
int sched_getaffinity(pid_t, size_t, cpu_set_t *);
int sched_setaffinity(pid_t, size_t, const cpu_set_t *);

static inline int __npk_cpu_bit(size_t i, size_t n, void *set, int op) {
    if (i / 8 >= n) return 0;
    unsigned char *b = (unsigned char *)set + i / 8;
    unsigned mask = 1u << (i % 8);
    if (op == 1) *b |= mask;
    if (op == 2) *b &= ~mask;
    return (*b & mask) != 0;
}
static inline int __npk_cpu_count(size_t n, const void *set) {
    int count = 0;
    const unsigned char *p = (const unsigned char *)set;
    for (size_t i = 0; i < n; i++)
        for (unsigned v = p[i]; v; v &= v - 1) count++;
    return count;
}
static inline int __npk_cpu_op(size_t n, void *out, const void *a, const void *b, int op) {
    unsigned char *p = (unsigned char *)out;
    const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;
    for (size_t i = 0; i < n; i++) {
        if (op == 0) p[i] = 0;
        else if (op == 1) p[i] = x[i] & y[i];
        else if (op == 2) p[i] = x[i] | y[i];
        else if (op == 3) p[i] = x[i] ^ y[i];
        else if (x[i] != y[i]) return 0;
    }
    return 1;
}
#define CPU_ZERO_S(n,s) ((void)__npk_cpu_op(n,s,0,0,0))
#define CPU_SET_S(i,n,s) ((void)__npk_cpu_bit(i,n,s,1))
#define CPU_CLR_S(i,n,s) ((void)__npk_cpu_bit(i,n,s,2))
#define CPU_ISSET_S(i,n,s) __npk_cpu_bit(i,n,(void *)(s),0)
#define CPU_COUNT_S(n,s) __npk_cpu_count(n,s)
#define CPU_EQUAL_S(n,a,b) __npk_cpu_op(n,0,a,b,4)
#define CPU_AND_S(n,d,a,b) ((void)__npk_cpu_op(n,d,a,b,1))
#define CPU_OR_S(n,d,a,b) ((void)__npk_cpu_op(n,d,a,b,2))
#define CPU_XOR_S(n,d,a,b) ((void)__npk_cpu_op(n,d,a,b,3))
#define CPU_ZERO(s) CPU_ZERO_S(sizeof(cpu_set_t),s)
#define CPU_SET(i,s) CPU_SET_S(i,sizeof(cpu_set_t),s)
#define CPU_CLR(i,s) CPU_CLR_S(i,sizeof(cpu_set_t),s)
#define CPU_ISSET(i,s) CPU_ISSET_S(i,sizeof(cpu_set_t),s)
#define CPU_COUNT(s) CPU_COUNT_S(sizeof(cpu_set_t),s)
#define CPU_EQUAL(a,b) CPU_EQUAL_S(sizeof(cpu_set_t),a,b)
#define CPU_AND(d,a,b) CPU_AND_S(sizeof(cpu_set_t),d,a,b)
#define CPU_OR(d,a,b) CPU_OR_S(sizeof(cpu_set_t),d,a,b)
#define CPU_XOR(d,a,b) CPU_XOR_S(sizeof(cpu_set_t),d,a,b)
#endif
__NPK_END
#endif
