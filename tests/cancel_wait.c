/* Cancel already sleeping waiters as well as requests racing entry. */
#define _GNU_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
static pthread_mutex_t m;
static pthread_cond_t c=PTHREAD_COND_INITIALIZER;
static sem_t s,ready;
static int mode,unlocked,fd[2];
static pthread_t child;

static void release(void *arg)
{
    (void)arg;
    CHECK(!pthread_mutex_unlock(&m));
    unlocked++;
}

static void *other(void *v)
{
    CHECK(!sem_wait(&s));
    return v;
}

static void *waiter(void *v)
{
    (void)v;
    struct timespec end,delay={60,0};
    CHECK(!clock_gettime(CLOCK_REALTIME,&end));
    end.tv_sec+=60;
    sigset_t mask;
    CHECK(!sigfillset(&mask) && !pthread_sigmask(SIG_SETMASK,&mask,NULL));
    if (mode<2) {
        CHECK(!pthread_mutex_lock(&m));
        pthread_cleanup_push(release,NULL);
        CHECK(!sem_post(&ready));
        for (;;) {
            if (mode) CHECK(!pthread_cond_timedwait(&c,&m,&end));
            else CHECK(!pthread_cond_wait(&c,&m));
        }
        pthread_cleanup_pop(0);
    }
    CHECK(!sem_post(&ready));
    char ch;
    switch (mode) {
    case 2: sem_wait(&s); break;
    case 3: sem_timedwait(&s,&end); break;
    case 4: pthread_join(child,NULL); break;
    case 5: read(fd[0],&ch,1); break;
    case 6: nanosleep(&delay,NULL); break;
    case 7: sigsuspend(&mask); break;
    case 8: pause(); break;
    case 9: clock_nanosleep(CLOCK_MONOTONIC,0,&delay,NULL); break;
    }
    return NULL;
}

int main(void)
{
    pthread_mutexattr_t attr;
    CHECK(!pthread_mutexattr_init(&attr));
    CHECK(!pthread_mutexattr_settype(&attr,PTHREAD_MUTEX_ERRORCHECK));
    CHECK(!pthread_mutex_init(&m,&attr) && !pthread_mutexattr_destroy(&attr));
    CHECK(!pipe(fd) && !sem_init(&s,0,0) && !sem_init(&ready,0,0));
    for (int pass=0;pass<2;pass++) for (mode=0;mode<10;mode++) {
        if (mode==4) CHECK(!pthread_create(&child,NULL,other,&s));
        pthread_t t;
        CHECK(!pthread_create(&t,NULL,waiter,NULL));
        CHECK(!sem_wait(&ready));
        if (mode<2) CHECK(!pthread_mutex_lock(&m));
        if (pass) {
            struct timespec delay={0,4000000};
            CHECK(!nanosleep(&delay,NULL));
        }
        CHECK(!pthread_cancel(t));
        if (mode<2) CHECK(!pthread_mutex_unlock(&m));
        void *v;
        CHECK(!pthread_join(t,&v) && v==PTHREAD_CANCELED);
        if (mode==4) {
            CHECK(!sem_post(&s));
            CHECK(!pthread_join(child,&v) && v==&s);
        }
        int tokens;
        CHECK(!sem_getvalue(&s,&tokens) && !tokens);
    }
    CHECK(unlocked==4 && !pthread_cond_destroy(&c) && !pthread_mutex_destroy(&m));
    CHECK(!sem_destroy(&s) && !sem_destroy(&ready));
    CHECK(!close(fd[0]) && !close(fd[1]));
    return 0;
}
