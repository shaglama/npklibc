/* Private diagnostics, object boundaries and counters close to saturation. */
#define _GNU_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <threads.h>
#include <limits.h>
#include <sys/resource.h>
#include <errno.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)

static int forbidden(void *arg) { (void)arg; _Exit(120); }

static void no_memory(void)
{
    struct rlimit original;
    CHECK(!getrlimit(RLIMIT_AS,&original));
    struct rlimit low={1,original.rlim_max};
    CHECK(!setrlimit(RLIMIT_AS,&low));
    tss_t key;
    thrd_t thread;
    int value;
    CHECK(tss_create(&key,NULL)==thrd_success);
    CHECK(tss_set(key,&value)==thrd_error && tss_get(key)==NULL);
    CHECK(thrd_create(&thread,forbidden,NULL)==thrd_nomem);
    tss_delete(key);
    CHECK(!setrlimit(RLIMIT_AS,&original));
}

static pthread_barrier_t reused;
static void *arrive(void *arg)
{
    int v=pthread_barrier_wait(&reused);
    CHECK(v==0 || v==PTHREAD_BARRIER_SERIAL_THREAD);
    return arg;
}

static void drain(void)
{
    for (int i=0;i<32;i++) {
        pthread_t t;
        CHECK(!pthread_barrier_init(&reused,NULL,2));
        CHECK(!pthread_create(&t,NULL,arrive,NULL));
        while (!__atomic_load_n(&reused.__state,__ATOMIC_ACQUIRE)) CHECK(!sched_yield());
        CHECK(pthread_barrier_destroy(&reused)==EBUSY);
        CHECK(pthread_barrier_wait(&reused)==PTHREAD_BARRIER_SERIAL_THREAD);
        CHECK(!pthread_barrier_destroy(&reused));
        CHECK(!pthread_barrier_init(&reused,NULL,1));
        CHECK(!pthread_join(t,NULL));
        CHECK(pthread_barrier_wait(&reused)==PTHREAD_BARRIER_SERIAL_THREAD);
        CHECK(!pthread_barrier_destroy(&reused));
    }
}

int main(void)
{
    no_memory();
    drain();
    pthread_rwlock_t rw;
    pthread_rwlockattr_t r;
    pthread_barrier_t b;
    pthread_barrierattr_t a;
    pthread_spinlock_t spin;
    CHECK(!pthread_rwlockattr_init(&r));
    CHECK(pthread_rwlockattr_setpshared(&r,-1)==EINVAL);
    CHECK(!pthread_rwlock_init(&rw,&r));
    rw.__state=1073741823;
    CHECK(pthread_rwlock_tryrdlock(&rw)==EAGAIN);
    CHECK(pthread_rwlock_destroy(&rw)==EBUSY);
    rw.__state=0;
    CHECK(!pthread_rwlock_destroy(&rw) && !pthread_rwlockattr_destroy(&r));
    CHECK(!pthread_barrierattr_init(&a));
    CHECK(pthread_barrierattr_setpshared(&a,2)==EINVAL);
    CHECK(pthread_barrier_init(&b,&a,0)==EINVAL);
    CHECK(pthread_barrier_init(&b,&a,UINT_MAX)==EINVAL);
    CHECK(!pthread_barrierattr_destroy(&a));
    CHECK(pthread_spin_init(&spin,2)==EINVAL);
    CHECK(!pthread_spin_init(&spin,0) && !pthread_spin_lock(&spin));
    CHECK(pthread_spin_destroy(&spin)==EBUSY);
    CHECK(!pthread_spin_unlock(&spin) && !pthread_spin_destroy(&spin));
    mtx_t m;
    CHECK(mtx_init(&m,4)==thrd_error);
    CHECK(thrd_join(thrd_current(),NULL)==thrd_error);
    const struct timespec bad={-1,0};
    CHECK(thrd_sleep(&bad,NULL)<-1);
    CHECK(!sched_yield());
    sem_t s;
    CHECK(!sem_init(&s,0,0));
    errno=ERANGE;
    CHECK(!sem_post(&s) && !sem_wait(&s) && errno==ERANGE);
    CHECK(!sem_destroy(&s));
    return 0;
}
