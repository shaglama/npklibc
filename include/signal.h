#ifndef NPKLIBC_SIGNAL_H
#define NPKLIBC_SIGNAL_H
#include <bits/features.h>
__NPK_BEGIN
typedef int sig_atomic_t;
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
#if __NPK_POSIX_ANY || __NPK_DEFAULT
#include <sys/types.h>
#include <bits/sigset.h>
#include <bits/timespec.h>
#include <bits/siginfo.h>
#define NSIG 65
#if __NPK_DEFAULT
#define _NSIG 65
#endif
#define ILL_ILLOPC 1
#define ILL_ILLOPN 2
#define ILL_ILLADR 3
#define ILL_ILLTRP 4
#define ILL_PRVOPC 5
#define ILL_PRVREG 6
#define ILL_COPROC 7
#define ILL_BADSTK 8
#define FPE_INTDIV 1
#define FPE_INTOVF 2
#define FPE_FLTDIV 3
#define FPE_FLTOVF 4
#define FPE_FLTUND 5
#define FPE_FLTRES 6
#define FPE_FLTINV 7
#define FPE_FLTSUB 8
#define SEGV_MAPERR 1
#define SEGV_ACCERR 2
#define BUS_ADRALN 1
#define BUS_ADRERR 2
#define BUS_OBJERR 3
#define TRAP_BRKPT 1
#define TRAP_TRACE 2
#define CLD_EXITED 1
#define CLD_KILLED 2
#define CLD_DUMPED 3
#define CLD_TRAPPED 4
#define CLD_STOPPED 5
#define CLD_CONTINUED 6
#define SI_USER 0
#define SI_QUEUE (-1)
#define SI_TIMER (-2)
#define SI_MESGQ (-3)
#define SI_ASYNCIO (-4)
#if __NPK_DEFAULT
#define SI_SIGIO (-5)
#define SI_TKILL (-6)
#define SI_KERNEL 128
#endif
#if __NPK_DEFAULT || __NPK_HAS_XOPEN
#define SIGPOLL SIGIO
#define POLL_IN 1
#define POLL_OUT 2
#define POLL_MSG 3
#define POLL_ERR 4
#define POLL_PRI 5
#define POLL_HUP 6
#endif
/* Linux signals 32 and 33 belong to the library. */
#define SIGRTMIN 34
#define SIGRTMAX 64
#if __NPK_GNU || __NPK_POSIX(199506L) || __NPK_XOPEN(500)
int pthread_kill(pthread_t, int);
int pthread_sigmask(int, const sigset_t *__restrict, sigset_t *__restrict);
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
#define SIGSTKSZ 32768
#define MINSIGSTKSZ 2048
#include <bits/stack.h>
#include <bits/ucontext.h>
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
int sigprocmask(int, const sigset_t *__restrict, sigset_t *__restrict);
int sigpending(sigset_t *);
int sigsuspend(const sigset_t *);
int sigaction(int, const struct sigaction *__restrict, struct sigaction *__restrict);
int sigaltstack(const stack_t *__restrict, stack_t *__restrict);
int kill(pid_t, int);
int pause(void);
#if __NPK_DEFAULT || __NPK_POSIX(199309L) || __NPK_XOPEN(500)
int sigwaitinfo(const sigset_t *__restrict, siginfo_t *__restrict);
int sigtimedwait(const sigset_t *__restrict, siginfo_t *__restrict, const struct timespec *__restrict);
int sigqueue(pid_t, int, union sigval);
#endif
#if __NPK_DEFAULT || __NPK_POSIX(199506L) || __NPK_XOPEN(500)
int sigwait(const sigset_t *__restrict, int *__restrict);
#endif
#if __NPK_DEFAULT || __NPK_POSIX(200809L) || __NPK_XOPEN(500)
int killpg(pid_t, int);
#endif
#if __NPK_DEFAULT || __NPK_XOPEN(500)
int siginterrupt(int, int);
#endif
#if __NPK_DEFAULT || __NPK_POSIX(200809L) || __NPK_XOPEN(700)
void psignal(int, const char *);
void psiginfo(const siginfo_t *, const char *);
#endif
#if __NPK_GNU || __NPK_POSIX(202405L)
#define SIG2STR_MAX 32
int sig2str(int, char *);
int str2sig(const char *__restrict, int *__restrict);
#endif
#endif
__NPK_END
#endif
