#ifndef NPKLIBC_SIGINFO_H
#define NPKLIBC_SIGINFO_H
#include <sys/types.h>
#include <bits/sigevent.h>
typedef struct {
    int si_signo, si_errno, si_code, __pad;
    pid_t si_pid;
    uid_t si_uid;
    union { int si_status; union sigval si_value; int si_int; void *si_ptr; };
    int __reserved[24];
} siginfo_t;
#endif
