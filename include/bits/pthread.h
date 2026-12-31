#ifndef NPKLIBC_BITS_PTHREAD_H
#define NPKLIBC_BITS_PTHREAD_H
typedef unsigned long pthread_t;
typedef unsigned int pthread_key_t;
typedef struct { unsigned long __data[5]; } pthread_attr_t;
typedef int pthread_once_t;
typedef struct { int __kind; } pthread_mutexattr_t;
typedef struct { int __clock; } pthread_condattr_t;
typedef struct {
    unsigned long __state;
    int __kind, __depth;
    unsigned long __prev, __next;
    int __error;
} pthread_mutex_t;
typedef struct { unsigned long __data[4]; } pthread_cond_t;
typedef struct { int __state, __shared; } pthread_rwlock_t;
typedef struct { int __shared; } pthread_rwlockattr_t;
typedef struct { int __state, __shared, __count, __skip; } pthread_barrier_t;
typedef struct { int __shared; } pthread_barrierattr_t;
typedef volatile int pthread_spinlock_t;
#define PTHREAD_STACK_MIN 16384
#define PTHREAD_KEYS_MAX 1024
#define PTHREAD_DESTRUCTOR_ITERATIONS 4
#endif
