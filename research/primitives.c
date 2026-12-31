#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <threads.h>
#include <unistd.h>
#include "timer.h"

#define CHECK(e) do { if (!(e)) _exit(__LINE__); } while (0)
enum { CALLS=500000, PASSES=4000 };
static pthread_barrier_t bar;
static sem_t request, reply;

/* Use the same Linux affinity operation for all four builds. Keep setup
   outside the timed loops and wait for the peer before timing anything. */
static void setup(int worker)
{
#ifdef PEER_CPU
    unsigned long mask[PEER_CPU/64+1]={0};
    unsigned cpu=worker ? PEER_CPU : MAIN_CPU;
    mask[cpu/64]=1UL<<(cpu%64);
    long status;
    __asm__ volatile ("syscall" : "=a"(status) : "a"(203L), "D"(0L), "S"(sizeof mask), "d"(mask)
                      : "rcx", "r11", "memory");
    CHECK(!status);
#else
    (void)worker;
#endif
    int rc=pthread_barrier_wait(&bar);
    CHECK(!rc || rc==PTHREAD_BARRIER_SERIAL_THREAD);
}

static int peer(void *unused)
{
    (void)unused;
    setup(1);
    for (int i=0;i<PASSES;i++) {
        CHECK(!sem_wait(&request));
        CHECK(!sem_post(&reply));
    }
    int count=0;
    for (int i=0;i<PASSES;i++) {
        int rc=pthread_barrier_wait(&bar);
        CHECK(!rc || rc==PTHREAD_BARRIER_SERIAL_THREAD);
        count+=rc==PTHREAD_BARRIER_SERIAL_THREAD;
    }
    return count;
}

int main(void)
{
    pthread_rwlock_t rw=PTHREAD_RWLOCK_INITIALIZER;
    pthread_spinlock_t spin;
    mtx_t m;
    thrd_t t;
    unsigned long row[10]={PASSES,CALLS}, start;
    CHECK(!pthread_spin_init(&spin,PTHREAD_PROCESS_PRIVATE));
    CHECK(!pthread_barrier_init(&bar,NULL,2));
    CHECK(mtx_init(&m,mtx_plain)==thrd_success);
    CHECK(!sem_init(&request,0,0) && !sem_init(&reply,0,0));
    CHECK(thrd_create(&t,peer,NULL)==thrd_success);
    setup(0);
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(!pthread_rwlock_rdlock(&rw) && !pthread_rwlock_unlock(&rw));
    row[2]=now()-start;
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(!pthread_rwlock_wrlock(&rw) && !pthread_rwlock_unlock(&rw));
    row[3]=now()-start;
    CHECK(!pthread_rwlock_rdlock(&rw));
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(pthread_rwlock_trywrlock(&rw)==EBUSY);
    row[4]=now()-start;
    CHECK(!pthread_rwlock_unlock(&rw));
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(!pthread_spin_lock(&spin) && !pthread_spin_unlock(&spin));
    row[5]=now()-start;
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(!sem_post(&reply) && !sem_wait(&reply));
    row[6]=now()-start;
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(mtx_lock(&m)==thrd_success && mtx_unlock(&m)==thrd_success);
    row[7]=now()-start;
    start=now();
    for (int i=0;i<PASSES;i++) CHECK(!sem_post(&request) && !sem_wait(&reply));
    row[8]=now()-start;
    int count=0;
    start=now();
    for (int i=0;i<PASSES;i++) {
        int rc=pthread_barrier_wait(&bar);
        CHECK(!rc || rc==PTHREAD_BARRIER_SERIAL_THREAD);
        count+=rc==PTHREAD_BARRIER_SERIAL_THREAD;
    }
    row[9]=now()-start;
    int other;
    CHECK(thrd_join(t,&other)==thrd_success && count+other==PASSES);
    CHECK(!sem_destroy(&request) && !sem_destroy(&reply) && !pthread_barrier_destroy(&bar));
    CHECK(!pthread_rwlock_destroy(&rw) && !pthread_spin_destroy(&spin));
    mtx_destroy(&m);
    return write(1,row,sizeof row)!=sizeof row;
}
