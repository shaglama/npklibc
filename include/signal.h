#ifndef NPKLIBC_SIGNAL_H
#define NPKLIBC_SIGNAL_H
typedef int sig_atomic_t;
typedef unsigned long sigset_t;
typedef void (*__npk_handler)(int);
#define SIG_DFL ((__npk_handler)0)
#define SIG_IGN ((__npk_handler)1)
#define SIG_ERR ((__npk_handler)-1)
#define SIGHUP 1
#define SIGINT 2
#define SIGQUIT 3
#define SIGILL 4
#define SIGTRAP 5
#define SIGABRT 6
#define SIGBUS 7
#define SIGFPE 8
#define SIGKILL 9
#define SIGUSR1 10
#define SIGSEGV 11
#define SIGUSR2 12
#define SIGPIPE 13
#define SIGALRM 14
#define SIGTERM 15
#define SIGSTKFLT 16
#define SIGCHLD 17
#define SIGCONT 18
#define SIGSTOP 19
#define SIGTSTP 20
#define SIGTTIN 21
#define SIGTTOU 22
#define SIGURG 23
#define SIGXCPU 24
#define SIGXFSZ 25
#define SIGVTALRM 26
#define SIGPROF 27
#define SIGWINCH 28
#define SIGIO 29
#define SIGPWR 30
#define SIGSYS 31
__npk_handler signal(int, __npk_handler);
int raise(int);
#if defined(_GNU_SOURCE) || defined(_POSIX_C_SOURCE) || defined(_XOPEN_SOURCE) || defined(_DEFAULT_SOURCE)
#include <sys/types.h>
#include <bits/timespec.h>
#include <bits/siginfo.h>
#define NSIG 65
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE)
#define _NSIG 65
#endif
#define SI_QUEUE (-1)
#define SI_MESGQ (-3)
#define SI_ASYNCIO (-4)
#if defined(_GNU_SOURCE) || _POSIX_C_SOURCE >= 199506L || _XOPEN_SOURCE >= 500
int pthread_kill(pthread_t, int);
int pthread_sigmask(int, const sigset_t *restrict, sigset_t *restrict);
#endif
#define SIG_BLOCK 0
#define SIG_UNBLOCK 1
#define SIG_SETMASK 2
#define SA_NOCLDSTOP 1
#define SA_NOCLDWAIT 2
#define SA_SIGINFO 4
#define SA_ONSTACK 0x08000000
#define SA_RESTART 0x10000000
#define SA_NODEFER 0x40000000
#define SA_RESETHAND 0x80000000U
#define SS_ONSTACK 1
#define SS_DISABLE 2
#define SIGSTKSZ 8192
#define MINSIGSTKSZ 2048
typedef struct { void *ss_sp; int ss_flags; size_t ss_size; } stack_t;
struct sigaction {
    union { __npk_handler sa_handler; void (*sa_sigaction)(int, siginfo_t *, void *); };
    unsigned long sa_flags;
    void (*__restorer)(void);
    sigset_t sa_mask;
};
int sigemptyset(sigset_t *);
int sigfillset(sigset_t *);
int sigaddset(sigset_t *, int);
int sigdelset(sigset_t *, int);
int sigismember(const sigset_t *, int);
int sigprocmask(int, const sigset_t *restrict, sigset_t *restrict);
int sigpending(sigset_t *);
int sigsuspend(const sigset_t *);
int sigaction(int, const struct sigaction *restrict, struct sigaction *restrict);
int sigaltstack(const stack_t *restrict, stack_t *restrict);
int kill(pid_t, int);
int pause(void);
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 199309L) || (defined(_XOPEN_SOURCE) && _XOPEN_SOURCE >= 500)
int sigwaitinfo(const sigset_t *restrict, siginfo_t *restrict);
int sigtimedwait(const sigset_t *restrict, siginfo_t *restrict, const struct timespec *restrict);
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 199506L) || (defined(_XOPEN_SOURCE) && _XOPEN_SOURCE >= 500)
int sigwait(const sigset_t *restrict, int *restrict);
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 200809L) || (defined(_XOPEN_SOURCE) && _XOPEN_SOURCE >= 500)
int killpg(pid_t, int);
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || (defined(_XOPEN_SOURCE) && _XOPEN_SOURCE >= 500)
int siginterrupt(int, int);
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 200809L) || (defined(_XOPEN_SOURCE) && _XOPEN_SOURCE >= 700)
void psignal(int, const char *);
#endif
#endif
#endif
