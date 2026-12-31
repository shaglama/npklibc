/* No upper timing bound beyond the runner watchdog. Absolute deadlines
   must not expire early, including when a different clock is selected. */
#define _GNU_SOURCE
#include <pthread.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) _Exit(__LINE__); } while (0)
static pthread_mutex_t m;
static pthread_cond_t cv;
static int stop;
static const struct timespec invalid={1,1000000000}, past={-1,0};

static struct timespec deadline(clockid_t clock)
{
    struct timespec t;
    CHECK(!clock_gettime(clock,&t));
    t.tv_nsec+=3000000;
    if (t.tv_nsec>=1000000000) { t.tv_sec++; t.tv_nsec-=1000000000; }
    return t;
}

static void expired(clockid_t clock, struct timespec t)
{
    struct timespec now;
    CHECK(!clock_gettime(clock,&now));
    CHECK(now.tv_sec>t.tv_sec || (now.tv_sec==t.tv_sec && now.tv_nsec>=t.tv_nsec));
}

static void *timeout(void *unused)
{
    (void)unused;
    errno=ERANGE;
    CHECK(pthread_mutex_timedlock(&m,&invalid)==EINVAL);
    CHECK(pthread_mutex_timedlock(&m,&past)==ETIMEDOUT);
    struct timespec end=deadline(CLOCK_REALTIME);
    CHECK(pthread_mutex_timedlock(&m,&end)==ETIMEDOUT);
    expired(CLOCK_REALTIME,end);
#ifdef EXPLICIT_CLOCK
    end=deadline(CLOCK_MONOTONIC);
    CHECK(pthread_mutex_clocklock(&m,CLOCK_MONOTONIC,&end)==ETIMEDOUT);
    expired(CLOCK_MONOTONIC,end);
    CHECK(pthread_mutex_clocklock(&m,CLOCK_PROCESS_CPUTIME_ID,&end)==EINVAL);
#endif
    CHECK(errno==ERANGE);
    return NULL;
}

static void *notify(void *arg)
{
    struct timespec end;
    CHECK(!clock_gettime(CLOCK_REALTIME,&end));
    end.tv_sec+=10;
    CHECK(!pthread_mutex_timedlock(&m,&end));
    stop=1;
    CHECK(!pthread_cond_signal(&cv));
    CHECK(!pthread_mutex_unlock(&m));
    return arg;
}

static void exercise(clockid_t clock)
{
    pthread_condattr_t a;
    clockid_t v;
    int shared;
    CHECK(!pthread_condattr_init(&a));
    CHECK(!pthread_condattr_getpshared(&a,&shared) && shared==PTHREAD_PROCESS_PRIVATE);
    CHECK(!pthread_condattr_setpshared(&a,PTHREAD_PROCESS_PRIVATE));
    CHECK(!pthread_condattr_getclock(&a,&v) && v==CLOCK_REALTIME);
    CHECK(!pthread_condattr_setclock(&a,clock));
    CHECK(!pthread_condattr_getclock(&a,&v) && v==clock);
    CHECK(!pthread_cond_init(&cv,&a));
    CHECK(!pthread_condattr_destroy(&a));
    CHECK(!pthread_cond_signal(&cv) && !pthread_cond_broadcast(&cv));
    errno=EDOM;
    CHECK(!pthread_mutex_lock(&m));
    CHECK(pthread_cond_timedwait(&cv,&m,&invalid)==EINVAL);
    CHECK(pthread_mutex_lock(&m)==EDEADLK);
    CHECK(pthread_cond_timedwait(&cv,&m,&past)==ETIMEDOUT);
    CHECK(pthread_mutex_lock(&m)==EDEADLK);
    struct timespec end=deadline(clock);
    CHECK(pthread_cond_timedwait(&cv,&m,&end)==ETIMEDOUT);
    expired(clock,end);
    CHECK(pthread_mutex_lock(&m)==EDEADLK);
#ifdef EXPLICIT_CLOCK
    clockid_t other=clock==CLOCK_REALTIME ? CLOCK_MONOTONIC : CLOCK_REALTIME;
    end=deadline(other);
    CHECK(pthread_cond_clockwait(&cv,&m,other,&end)==ETIMEDOUT);
    expired(other,end);
    CHECK(pthread_cond_clockwait(&cv,&m,CLOCK_THREAD_CPUTIME_ID,&end)==EINVAL);
    CHECK(pthread_mutex_lock(&m)==EDEADLK);
#endif
    CHECK(errno==EDOM);
    stop=0;
    pthread_t t;
    CHECK(!pthread_create(&t,NULL,notify,NULL));
    CHECK(!clock_gettime(clock,&end));
    end.tv_sec+=10;
    while (!stop) CHECK(!pthread_cond_timedwait(&cv,&m,&end));
    CHECK(pthread_mutex_lock(&m)==EDEADLK);
    CHECK(!pthread_mutex_unlock(&m) && !pthread_join(t,NULL));
    CHECK(!pthread_cond_destroy(&cv));
}

int main(void)
{
    pthread_mutexattr_t a;
    CHECK(!pthread_mutexattr_init(&a));
    CHECK(!pthread_mutexattr_settype(&a,PTHREAD_MUTEX_ERRORCHECK));
    CHECK(!pthread_mutex_init(&m,&a) && !pthread_mutexattr_destroy(&a));
    CHECK(!pthread_mutex_timedlock(&m,&past));
    pthread_t t;
    CHECK(!pthread_create(&t,NULL,timeout,NULL) && !pthread_join(t,NULL));
    CHECK(!pthread_mutex_unlock(&m));
    exercise(CLOCK_REALTIME);
    exercise(CLOCK_MONOTONIC);
    return pthread_mutex_destroy(&m);
}
