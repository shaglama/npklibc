#ifndef NPKLIBC_SYS_SELECT_H
#define NPKLIBC_SYS_SELECT_H
#include <bits/timespec.h>
#include <bits/timeval.h>
#include <bits/sigset.h>
#include <signal.h>
#include <bits/features.h>
__NPK_BEGIN

#define FD_SETSIZE 1024
typedef struct { unsigned long __words[FD_SETSIZE/64]; } fd_set;
static inline void __npk_fd_zero(fd_set *set)
{
    for (int i=0;i<FD_SETSIZE/64;i++) set->__words[i]=0;
}
static inline void __npk_fd_set(int fd, fd_set *set)
{
    set->__words[fd/64] |= 1UL<<(fd%64);
}
static inline void __npk_fd_clear(int fd, fd_set *set)
{
    set->__words[fd/64] &= ~(1UL<<(fd%64));
}
static inline int __npk_fd_isset(int fd, const fd_set *set)
{
    return (set->__words[fd/64]>>(fd%64))&1;
}
#define FD_ZERO(set) __npk_fd_zero(set)
#define FD_SET(fd,set) __npk_fd_set((fd),(set))
#define FD_CLR(fd,set) __npk_fd_clear((fd),(set))
#define FD_ISSET(fd,set) __npk_fd_isset((fd),(set))

int select(int, fd_set *__restrict, fd_set *__restrict, fd_set *__restrict, struct timeval *__restrict);
int pselect(int, fd_set *__restrict, fd_set *__restrict, fd_set *__restrict,
            const struct timespec *__restrict, const sigset_t *__restrict);
__NPK_END
#endif
