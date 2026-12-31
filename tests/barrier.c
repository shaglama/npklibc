#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
enum { N=6, ROUNDS=600 };
static pthread_barrier_t bar;
static int data[N], serial[N];
static int meet(void)
{
    int r=pthread_barrier_wait(&bar);
    CHECK(!r || r==PTHREAD_BARRIER_SERIAL_THREAD);
    return r==PTHREAD_BARRIER_SERIAL_THREAD;
}

static void *worker(void *p)
{
    int *slot=p;
    for (int round=1;round<=ROUNDS;round++) {
        *slot=round;
        serial[slot-data]+=meet();
        for (int i=0;i<N;i++) CHECK(data[i]==round);
        serial[slot-data]+=meet();
    }
    return p;
}

/* Exactly two arrivals per group. More callers than the group size. */
static void *pair(void *p)
{
    *(int *)p=meet();
    return NULL;
}

int main(void)
{
    pthread_barrierattr_t a;
    int v, total=0;
    CHECK(!pthread_barrierattr_init(&a));
    CHECK(!pthread_barrierattr_getpshared(&a,&v) && v==PTHREAD_PROCESS_PRIVATE);
    CHECK(!pthread_barrierattr_setpshared(&a,PTHREAD_PROCESS_PRIVATE));
    CHECK(!pthread_barrier_init(&bar,&a,1));
    CHECK(meet() && meet());
    CHECK(!pthread_barrier_destroy(&bar));
    CHECK(!pthread_barrier_init(&bar,&a,N));
    CHECK(!pthread_barrierattr_destroy(&a));
    pthread_t threads[N];
    for (int i=0;i<N;i++) CHECK(!pthread_create(threads+i,NULL,worker,data+i));
    for (int i=0;i<N;i++) {
        CHECK(!pthread_join(threads[i],NULL));
        total+=serial[i];
    }
    CHECK(total==2*ROUNDS && !pthread_barrier_destroy(&bar));
    CHECK(!pthread_barrier_init(&bar,NULL,2));
    for (int i=0;i<N;i++) CHECK(!pthread_create(threads+i,NULL,pair,data+i));
    total=0;
    for (int i=0;i<N;i++) {
        CHECK(!pthread_join(threads[i],NULL));
        total+=data[i];
    }
    CHECK(total==N/2 && !pthread_barrier_destroy(&bar));
    return 0;
}
