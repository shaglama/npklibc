#ifndef NPKLIBC_BITS_WAIT_STATUS_H
#define NPKLIBC_BITS_WAIT_STATUS_H
#define WNOHANG 1
#define WUNTRACED 2
#define WEXITSTATUS(s) (((s)>>8)&255)
#define WTERMSIG(s) ((s)&127)
#define WSTOPSIG(s) WEXITSTATUS(s)
#define WIFEXITED(s) (WTERMSIG(s)==0)
#define WIFSIGNALED(s) (((unsigned)((s)&127)-1U)<126U)
#define WIFSTOPPED(s) (((s)&255)==127)
#define WCOREDUMP(s) ((s)&128)
#endif
