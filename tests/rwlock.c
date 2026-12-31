#define _GNU_SOURCE
#include <pthread.h>
#include <errno.h>
#include <stdlib.h>
#include <time.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
static pthread_rwlock_t rw=PTHREAD_RWLOCK_INITIALIZER;
static pthread_spinlock_t spin;
static long value, mirror, visits;
static int writing;

static void *blocked(void *arg)
{
    const struct timespec bad={1,1000000000}, past={-1,0};
    errno=ERANGE;
    CHECK(pthread_spin_trylock(&spin)==EBUSY);
    CHECK(pthread_rwlock_trywrlock(&rw)==EBUSY);
    CHECK(pthread_rwlock_timedwrlock(&rw,&bad)==EINVAL);
    CHECK(pthread_rwlock_timedwrlock(&rw,&past)==ETIMEDOUT);
    if (writing) {
        CHECK(pthread_rwlock_tryrdlock(&rw)==EBUSY);
        CHECK(pthread_rwlock_timedrdlock(&rw,&bad)==EINVAL);
        CHECK(pthread_rwlock_timedrdlock(&rw,&past)==ETIMEDOUT);
    } else {
        CHECK(!pthread_rwlock_tryrdlock(&rw));
        CHECK(!pthread_rwlock_timedrdlock(&rw,&past));
        CHECK(!pthread_rwlock_unlock(&rw) && !pthread_rwlock_unlock(&rw));
    }
#ifdef EXPLICIT_CLOCK
    struct timespec end,now;
    CHECK(!clock_gettime(CLOCK_MONOTONIC,&end));
    end.tv_nsec+=3000000;
    if (end.tv_nsec>=1000000000) { end.tv_sec++; end.tv_nsec-=1000000000; }
    int rc=writing ? pthread_rwlock_clockrdlock(&rw,CLOCK_MONOTONIC,&end)
                   : pthread_rwlock_clockwrlock(&rw,CLOCK_MONOTONIC,&end);
    CHECK(rc==ETIMEDOUT);
    CHECK(!clock_gettime(CLOCK_MONOTONIC,&now));
    CHECK(now.tv_sec>end.tv_sec || (now.tv_sec==end.tv_sec && now.tv_nsec>=end.tv_nsec));
    CHECK(pthread_rwlock_clockrdlock(&rw,CLOCK_PROCESS_CPUTIME_ID,&end)==EINVAL);
    CHECK(pthread_rwlock_clockwrlock(&rw,CLOCK_PROCESS_CPUTIME_ID,&end)==EINVAL);
#endif
    CHECK(errno==ERANGE);
    return arg;
}

static void *worker(void *p)
{
    for (int i=0;i<4000;i++) {
        if (p) {
            CHECK(!pthread_rwlock_wrlock(&rw));
            value++;
            mirror=3*value;
        } else {
            CHECK(!pthread_rwlock_rdlock(&rw));
            CHECK(!pthread_rwlock_rdlock(&rw));
            CHECK(mirror==3*value);
            CHECK(!pthread_rwlock_unlock(&rw));
        }
        CHECK(!pthread_rwlock_unlock(&rw));
        CHECK(!pthread_spin_lock(&spin));
        visits++;
        CHECK(!pthread_spin_unlock(&spin));
    }
    return p;
}

int main(void)
{
    pthread_t t[6];
    CHECK(!pthread_spin_init(&spin,PTHREAD_PROCESS_PRIVATE));
    CHECK(!pthread_spin_trylock(&spin));
    for (writing=0;writing<=1;writing++) {
        CHECK(!(writing ? pthread_rwlock_trywrlock(&rw) : pthread_rwlock_rdlock(&rw)));
        CHECK(!pthread_create(t,NULL,blocked,NULL));
        CHECK(!pthread_join(*t,NULL));
        CHECK(!pthread_rwlock_unlock(&rw));
    }
    CHECK(!pthread_spin_unlock(&spin));
    CHECK(!pthread_rwlock_destroy(&rw));
    pthread_rwlockattr_t a;
    int shared;
    CHECK(!pthread_rwlockattr_init(&a));
    CHECK(!pthread_rwlockattr_getpshared(&a,&shared) && shared==PTHREAD_PROCESS_PRIVATE);
    CHECK(!pthread_rwlockattr_setpshared(&a,PTHREAD_PROCESS_PRIVATE));
    CHECK(!pthread_rwlock_init(&rw,&a) && !pthread_rwlockattr_destroy(&a));
    const struct timespec past={-1,0};
    CHECK(!pthread_rwlock_timedwrlock(&rw,&past) && !pthread_rwlock_unlock(&rw));
    for (int i=0;i<6;i++) CHECK(!pthread_create(t+i,NULL,worker,i<2 ? &value : NULL));
    for (int i=0;i<6;i++) CHECK(!pthread_join(t[i],NULL));
    CHECK(value==8000 && mirror==24000 && visits==24000);
    CHECK(!pthread_spin_destroy(&spin) && !pthread_rwlock_destroy(&rw));
    return 0;
}
