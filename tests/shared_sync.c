#define _GNU_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
struct shared {
    pthread_rwlock_t rw;
    pthread_spinlock_t spin;
    pthread_barrier_t bar;
    sem_t ready, done;
    int counter, value;
};
static void add(struct shared *s)
{
    for (int i=0;i<1000;i++) {
        CHECK(!pthread_spin_lock(&s->spin));
        s->counter++;
        CHECK(!pthread_spin_unlock(&s->spin));
    }
}

int main(void)
{
    struct shared *s=mmap(NULL,sizeof *s,PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
    CHECK(s!=MAP_FAILED);
    pthread_rwlockattr_t r;
    pthread_barrierattr_t b;
    int v;
    CHECK(!pthread_rwlockattr_init(&r) && !pthread_rwlockattr_setpshared(&r,PTHREAD_PROCESS_SHARED));
    CHECK(!pthread_rwlockattr_getpshared(&r,&v) && v==PTHREAD_PROCESS_SHARED);
    CHECK(!pthread_rwlock_init(&s->rw,&r) && !pthread_rwlockattr_destroy(&r));
    CHECK(!pthread_barrierattr_init(&b) && !pthread_barrierattr_setpshared(&b,PTHREAD_PROCESS_SHARED));
    CHECK(!pthread_barrierattr_getpshared(&b,&v) && v==PTHREAD_PROCESS_SHARED);
    CHECK(!pthread_barrier_init(&s->bar,&b,2) && !pthread_barrierattr_destroy(&b));
    CHECK(!pthread_spin_init(&s->spin,PTHREAD_PROCESS_SHARED));
    CHECK(!sem_init(&s->ready,1,0) && !sem_init(&s->done,1,0));
    pid_t child=fork();
    CHECK(child>=0);
    /* Bound either process even if a broken shared futex strands its peer. */
    alarm(10);
    for (int i=1;i<=200;i++) {
        if (child) CHECK(!pthread_rwlock_wrlock(&s->rw));
        int rc=pthread_barrier_wait(&s->bar);
        CHECK(rc==0 || rc==PTHREAD_BARRIER_SERIAL_THREAD);
        if (child) {
            CHECK(!sem_wait(&s->ready));
            s->value=i;
            CHECK(!pthread_rwlock_unlock(&s->rw));
            CHECK(!sem_wait(&s->done));
        } else {
            CHECK(!sem_post(&s->ready));
            CHECK(!pthread_rwlock_rdlock(&s->rw));
            CHECK(s->value==i);
            CHECK(!pthread_rwlock_unlock(&s->rw) && !sem_post(&s->done));
        }
    }
    add(s);
    if (!child) _Exit(0);
    int status;
    CHECK(waitpid(child,&status,0)==child && status==0 && s->counter==2000);
    alarm(0);
    CHECK(!sem_destroy(&s->ready) && !sem_destroy(&s->done));
    CHECK(!pthread_barrier_destroy(&s->bar) && !pthread_spin_destroy(&s->spin));
    CHECK(!pthread_rwlock_destroy(&s->rw));
    CHECK(!munmap(s,sizeof *s));
    return 0;
}
