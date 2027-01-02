#ifndef NPKLIBC_SEMAPHORE_H
#define NPKLIBC_SEMAPHORE_H
#include <bits/features.h>
#include <time.h>
__NPK_BEGIN
#if __NPK_GNU || __NPK_POSIX(202405L)
#include <bits/open_flags.h>
#endif

typedef struct { unsigned long __state; int __shared, __skip; } sem_t;
#define SEM_FAILED ((sem_t *)0)
sem_t *sem_open(const char *, int, ...);
int sem_close(sem_t *);
int sem_unlink(const char *);
int sem_init(sem_t *, int, unsigned);
int sem_destroy(sem_t *);
int sem_getvalue(sem_t *__restrict, int *__restrict);
int sem_post(sem_t *);
int sem_wait(sem_t *);
int sem_trywait(sem_t *);
int sem_timedwait(sem_t *__restrict, const struct timespec *__restrict);
#if __NPK_GNU || __NPK_POSIX(202405L) || __NPK_XOPEN(800)
int sem_clockwait(sem_t *__restrict, clockid_t, const struct timespec *__restrict);
#endif
__NPK_END
#endif
