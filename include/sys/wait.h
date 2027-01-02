#ifndef NPKLIBC_WAIT_H
#define NPKLIBC_WAIT_H
#include <sys/types.h>
#include <bits/siginfo.h>
#include <bits/wait_status.h>
#include <bits/features.h>
__NPK_BEGIN
#define WSTOPPED 2
#define WEXITED 4
#define WCONTINUED 8
#define WNOWAIT 0x01000000
typedef enum { P_ALL, P_PID, P_PGID } idtype_t;
#define WIFCONTINUED(s) ((s)==65535)
pid_t wait(int *);
pid_t waitpid(pid_t, int *, int);
int waitid(idtype_t, id_t, siginfo_t *, int);
#if __NPK_DEFAULT
struct rusage;
pid_t wait3(int *, int, struct rusage *);
pid_t wait4(pid_t, int *, int, struct rusage *);
#endif
__NPK_END
#endif
