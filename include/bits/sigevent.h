#ifndef NPKLIBC_BITS_SIGEVENT_H
#define NPKLIBC_BITS_SIGEVENT_H
#include <bits/pthread.h>
#include <bits/features.h>
__NPK_BEGIN
#define SIGEV_SIGNAL 0
#define SIGEV_NONE 1
#define SIGEV_THREAD 2
union sigval { int sival_int; void *sival_ptr; };
struct sigevent {
    union sigval sigev_value;
    int sigev_signo, sigev_notify;
    void (*sigev_notify_function)(union sigval);
    pthread_attr_t *sigev_notify_attributes;
    long __reserved[4];
};
__NPK_END
#endif
