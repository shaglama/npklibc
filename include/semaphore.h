#ifndef NPKLIBC_SEMAPHORE_H
#define NPKLIBC_SEMAPHORE_H
#include <time.h>

typedef struct { unsigned long __state; int __shared, __skip; } sem_t;
#define SEM_FAILED ((sem_t *)0)
sem_t *sem_open(const char *, int, ...);
int sem_close(sem_t *);
int sem_unlink(const char *);
int sem_init(sem_t *, int, unsigned);
int sem_destroy(sem_t *);
int sem_getvalue(sem_t *restrict, int *restrict);
int sem_post(sem_t *);
int sem_wait(sem_t *);
int sem_trywait(sem_t *);
int sem_timedwait(sem_t *restrict, const struct timespec *restrict);
#if defined(_GNU_SOURCE) || _POSIX_C_SOURCE >= 202405L || _XOPEN_SOURCE >= 800
int sem_clockwait(sem_t *restrict, clockid_t, const struct timespec *restrict);
#endif
#endif
