#ifndef NPKLIBC_WAIT_H
#define NPKLIBC_WAIT_H
#include <sys/types.h>
#include <bits/siginfo.h>
#define WNOHANG 1
#define WUNTRACED 2
#define WSTOPPED 2
#define WEXITED 4
#define WCONTINUED 8
#define WNOWAIT 0x01000000
typedef enum { P_ALL, P_PID, P_PGID } idtype_t;
#define WEXITSTATUS(s) (((s)>>8)&255)
#define WTERMSIG(s) ((s)&127)
#define WSTOPSIG(s) WEXITSTATUS(s)
#define WIFEXITED(s) (WTERMSIG(s)==0)
#define WIFSIGNALED(s) (((unsigned)((s)&127)-1U)<126U)
#define WIFSTOPPED(s) (((s)&255)==127)
#define WIFCONTINUED(s) ((s)==65535)
#define WCOREDUMP(s) ((s)&128)
pid_t wait(int *);
pid_t waitpid(pid_t, int *, int);
int waitid(idtype_t, id_t, siginfo_t *, int);
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE)
struct rusage;
pid_t wait3(int *, int, struct rusage *);
pid_t wait4(pid_t, int *, int, struct rusage *);
#endif
#endif
