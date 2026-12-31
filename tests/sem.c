#define _GNU_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <limits.h>
#include <stdlib.h>
#include <signal.h>
#include <errno.h>
#include <unistd.h>
#include <sys/wait.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
static sem_t ready,ack;
static int message;
static volatile sig_atomic_t delivered;
static void handler(int sig)
{
    if (sig==SIGUSR1) delivered=1;
    if (sig==SIGUSR2 && sem_post(&ready)) _Exit(120);
}

static void *worker(void *arg)
{
    for (int i=1;i<=1500;i++) {
        CHECK(!sem_wait(&ready));
        CHECK(message==i);
        CHECK(!sem_post(&ack));
    }
    return arg;
}

static void interrupt(void)
{
    struct sigaction sa={0};
    sa.sa_handler=handler;
    CHECK(!sigemptyset(&sa.sa_mask));
    CHECK(!sigaction(SIGUSR1,&sa,NULL) && !sigaction(SIGUSR2,&sa,NULL));
    CHECK(!raise(SIGUSR2) && !sem_trywait(&ready));
    pid_t parent=getpid(), child=fork();
    CHECK(child>=0);
    if (!child) {
        struct timespec tick={0,3000000};
        for (int i=0;i<5;i++) {
            CHECK(!nanosleep(&tick,NULL));
            CHECK(!kill(parent,SIGUSR1));
        }
        _Exit(0);
    }
    struct timespec end;
    CHECK(!clock_gettime(CLOCK_REALTIME,&end));
    end.tv_sec+=2;
    int rc=sem_timedwait(&ready,&end), err=errno;
    int status;
    pid_t p;
    do { p=waitpid(child,&status,0); } while (p<0 && errno==EINTR);
    CHECK(p==child && status==0);
    CHECK(delivered && rc==-1 && err==EINTR);
}

int main(void)
{
    int v;
    CHECK(sysconf(_SC_SEM_VALUE_MAX)==SEM_VALUE_MAX);
    CHECK(sem_init(&ready,0,(unsigned)SEM_VALUE_MAX+1)==-1 && errno==EINVAL);
    CHECK(!sem_init(&ready,0,SEM_VALUE_MAX));
    CHECK(sem_post(&ready)==-1 && errno==EOVERFLOW);
    CHECK(!sem_getvalue(&ready,&v) && v==SEM_VALUE_MAX);
    CHECK(!sem_destroy(&ready));
    CHECK(!sem_init(&ready,0,1) && !sem_init(&ack,0,0));
    const struct timespec past={-1,0}, bad={0,-1};
    CHECK(!sem_timedwait(&ready,&past));
    CHECK(sem_trywait(&ready)==-1 && errno==EAGAIN);
    CHECK(sem_timedwait(&ready,&past)==-1 && errno==ETIMEDOUT);
    CHECK(sem_timedwait(&ready,&bad)==-1 && errno==EINVAL);
#ifdef EXPLICIT_CLOCK
    struct timespec end,now;
    CHECK(!clock_gettime(CLOCK_MONOTONIC,&end));
    end.tv_nsec+=3000000;
    if (end.tv_nsec>=1000000000) { end.tv_sec++; end.tv_nsec-=1000000000; }
    CHECK(sem_clockwait(&ready,CLOCK_MONOTONIC,&end)==-1 && errno==ETIMEDOUT);
    CHECK(!clock_gettime(CLOCK_MONOTONIC,&now));
    CHECK(now.tv_sec>end.tv_sec || (now.tv_sec==end.tv_sec && now.tv_nsec>=end.tv_nsec));
    CHECK(sem_clockwait(&ready,CLOCK_THREAD_CPUTIME_ID,&end)==-1 && errno==EINVAL);
#endif
    interrupt();
    pthread_t t;
    CHECK(!pthread_create(&t,NULL,worker,NULL));
    for (int i=1;i<=1500;i++) {
        message=i;
        CHECK(!sem_post(&ready) && !sem_wait(&ack));
    }
    CHECK(!pthread_join(t,NULL));
    CHECK(!sem_getvalue(&ready,&v) && v==0);
    CHECK(!sem_destroy(&ready) && !sem_destroy(&ack));
    return 0;
}
