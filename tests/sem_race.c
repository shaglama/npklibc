#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <semaphore.h>
#include <errno.h>
#include <stdlib.h>
#include <time.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
enum { N=6, POSTS=3000 };
static sem_t pool;
static pthread_barrier_t bar;
static int acquired[N];

static void *worker(void *p)
{
    int *count=p;
    struct timespec past={0,0};
    for (int i=0;i<12;i++) CHECK(sem_timedwait(&pool,&past)==-1 && errno==ETIMEDOUT);
    int r=pthread_barrier_wait(&bar);
    CHECK(!r || r==PTHREAD_BARRIER_SERIAL_THREAD);
    for (int i=0;i<POSTS/N;i++) {
        struct timespec end;
        CHECK(!clock_gettime(CLOCK_REALTIME,&end));
        end.tv_nsec+=10000;
        if (end.tv_nsec>=1000000000) { end.tv_sec++; end.tv_nsec-=1000000000; }
        if (sem_timedwait(&pool,&end)) {
            CHECK(errno==ETIMEDOUT);
            CHECK(!sem_wait(&pool));
        }
        (*count)++;
    }
    return NULL;
}

int main(void)
{
    pthread_t t[N];
    CHECK(!sem_init(&pool,0,0));
    CHECK(!pthread_barrier_init(&bar,NULL,N+1));
    for (int i=0;i<N;i++) CHECK(!pthread_create(t+i,NULL,worker,acquired+i));
    int r=pthread_barrier_wait(&bar);
    CHECK(!r || r==PTHREAD_BARRIER_SERIAL_THREAD);
    for (int i=0;i<POSTS;i++) {
        if (!(i%100)) {
            struct timespec tick={0,100000};
            CHECK(!nanosleep(&tick,NULL));
        }
        CHECK(!sem_post(&pool));
    }
    for (int i=0;i<N;i++) {
        CHECK(!pthread_join(t[i],NULL));
        CHECK(acquired[i]==POSTS/N);
    }
    CHECK(sem_trywait(&pool)==-1 && errno==EAGAIN);
#ifdef NPK
    CHECK(pool.__state==0);
#endif
    CHECK(!sem_destroy(&pool) && !pthread_barrier_destroy(&bar));
    return 0;
}
