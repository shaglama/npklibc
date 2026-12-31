/* Deliberately inspect npklibc's private ABI in this probe only. */
#define _GNU_SOURCE
#include <pthread.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) _Exit(__LINE__); } while (0)
static pthread_mutex_t m=PTHREAD_ERRORCHECK_MUTEX_INITIALIZER_NP;
static pthread_mutex_t r=PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
static pthread_cond_t cv=PTHREAD_COND_INITIALIZER;
static int ready[2];
extern long npk_sys6(long,long,long,long,long,long,long);

static void *waiter(void *unused)
{
    CHECK(!pthread_mutex_lock(&m));
    CHECK(write(ready[1],"!",1)==1);
    CHECK(!pthread_cond_wait(&cv,&m));
    CHECK(pthread_mutex_lock(&m)==EDEADLK);
    CHECK(!pthread_mutex_unlock(&m));
    return unused;
}

static void poke(unsigned long node)
{
    /* The caller holds m, the sole node is registered and there are no
       timeouts or other signalers. Wake the kernel wait without selecting
       the node. A second successful poke proves that it parked again. */
    CHECK(node);
    struct timespec start,now;
    CHECK(!clock_gettime(CLOCK_MONOTONIC,&start));
    for (;;) {
        long rc=npk_sys6(202,node+16,129,1,0,0,0);
        if (rc==1) break;
        CHECK(rc==0);
        CHECK(!clock_gettime(CLOCK_MONOTONIC,&now));
        CHECK(now.tv_sec-start.tv_sec<5);
        npk_sys6(24,0,0,0,0,0,0);
    }
}

int main(void)
{
    pthread_mutexattr_t a;
    pthread_condattr_t c;
    int v;
    CHECK(!pthread_mutexattr_init(&a));
    CHECK(pthread_mutexattr_settype(&a,-1)==EINVAL);
    CHECK(pthread_mutexattr_setrobust(&a,2)==EINVAL);
    CHECK(pthread_mutexattr_setprotocol(&a,PTHREAD_PRIO_INHERIT)==ENOTSUP);
    CHECK(pthread_mutexattr_setprotocol(&a,PTHREAD_PRIO_PROTECT)==ENOTSUP);
    CHECK(pthread_mutexattr_setprotocol(&a,3)==EINVAL);
    CHECK(pthread_mutexattr_setpshared(&a,PTHREAD_PROCESS_SHARED)==ENOTSUP);
    CHECK(pthread_mutexattr_setpshared(&a,-1)==EINVAL);
    CHECK(!pthread_mutexattr_setrobust(&a,PTHREAD_MUTEX_ROBUST));
    CHECK(!pthread_mutexattr_settype(&a,PTHREAD_MUTEX_ERRORCHECK));
    CHECK(!pthread_mutexattr_getrobust(&a,&v) && v==PTHREAD_MUTEX_ROBUST);
    CHECK(!pthread_mutexattr_setrobust(&a,PTHREAD_MUTEX_STALLED));
    CHECK(!pthread_mutexattr_gettype(&a,&v) && v==PTHREAD_MUTEX_ERRORCHECK);
    CHECK(!pthread_mutexattr_destroy(&a));
    CHECK(!pthread_condattr_init(&c));
    CHECK(pthread_condattr_setclock(&c,CLOCK_THREAD_CPUTIME_ID)==EINVAL);
    CHECK(pthread_condattr_setpshared(&c,PTHREAD_PROCESS_SHARED)==ENOTSUP);
    CHECK(pthread_condattr_setpshared(&c,4)==EINVAL);
    CHECK(!pthread_condattr_destroy(&c));
    CHECK(!pthread_mutex_lock(&r) && !pthread_mutex_lock(&r));
    CHECK(!pthread_mutex_unlock(&r));
    r.__depth=INT_MAX;
    CHECK(pthread_mutex_trylock(&r)==EAGAIN);
    r.__depth=1;
    CHECK(!pthread_mutex_unlock(&r) && !pthread_mutex_destroy(&r));
    CHECK(pthread_mutex_consistent(&m)==EINVAL);
    CHECK(pthread_cond_wait(&cv,&m)==EPERM);
    CHECK(!pthread_cond_destroy(&cv) && !pthread_cond_init(&cv,NULL));
    CHECK(!pipe(ready));
    pthread_t t;
    char ch;
    CHECK(!pthread_create(&t,NULL,waiter,NULL));
    CHECK(read(ready[0],&ch,1)==1);
    CHECK(!pthread_mutex_lock(&m));
    CHECK(pthread_mutex_destroy(&m)==EBUSY);
    CHECK(pthread_cond_destroy(&cv)==EBUSY);
    unsigned long node=cv.__data[1];
    poke(node);
    poke(node);
    CHECK(!pthread_cond_signal(&cv));
    CHECK(!pthread_cond_destroy(&cv));
    CHECK(!pthread_mutex_unlock(&m));
    CHECK(!pthread_join(t,NULL));
    return pthread_mutex_destroy(&m);
}
