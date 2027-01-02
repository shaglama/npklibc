#ifndef NPKLIBC_SIGINFO_H
#define NPKLIBC_SIGINFO_H
#include <sys/types.h>
#include <bits/sigevent.h>
typedef struct {
    int si_signo, si_errno, si_code, __pad;
    union {
        struct {
            union {
                struct { pid_t si_pid; uid_t si_uid; };
                struct { int si_timerid, si_overrun; };
            };
            union {
                union sigval si_value;
                int si_int;
                void *si_ptr;
                struct { int si_status; clock_t si_utime, si_stime; };
            };
        };
        struct { void *si_addr; short si_addr_lsb; };
        struct { long si_band; int si_fd; };
        struct { void *si_call_addr; int si_syscall; unsigned si_arch; };
        int __reserved[28];
    };
} siginfo_t;
#endif
