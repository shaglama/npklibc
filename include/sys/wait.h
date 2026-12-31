#ifndef NPKLIBC_WAIT_H
#define NPKLIBC_WAIT_H
#include <sys/types.h>
#define WNOHANG 1
#define WUNTRACED 2
#define WCONTINUED 8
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
#endif
