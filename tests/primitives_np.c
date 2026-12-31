/* Private diagnostics, object boundaries and counters close to saturation. */
#define _GNU_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <threads.h>
#include <limits.h>
#include <errno.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)

int main(void)
{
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
