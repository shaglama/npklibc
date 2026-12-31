/* Pending requests, lexical cleanup and non-cancellation points. */
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
static pthread_key_t key;
static pthread_once_t once=PTHREAD_ONCE_INIT;
static sem_t ready, block;
static int seq[8], n, calls, mode, spinning;
static int marks[]={0,1,2,3,4,5};
static void record(void *arg) { seq[n++]=*(int *)arg; }

static void initialize(void)
{
    if (++calls>1) return;
    pthread_cleanup_push(record,marks+2);
    CHECK(!sem_post(&ready));
    sem_wait(&block);
    pthread_cleanup_pop(0);
    _Exit(101);
}

static void *worker(void *arg)
{
    (void)arg;
    int old;
    errno=EDOM;
    CHECK(!pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,&old) && old==PTHREAD_CANCEL_ENABLE);
    CHECK(!pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED,&old) && old==PTHREAD_CANCEL_DEFERRED);
    CHECK(errno==EDOM);
    CHECK(!pthread_setspecific(key,marks+5));
    pthread_cleanup_push(record,marks+4);
    pthread_cleanup_push(record,marks+1);
    pthread_cleanup_pop(1);
    pthread_cleanup_push(record,marks);
    pthread_cleanup_pop(0);
    CHECK(n==1 && seq[0]==1);
    pthread_cleanup_push(record,marks+3);
    if (mode==0) pthread_exit(marks);
    if (mode==1) {
        CHECK(!pthread_cancel(pthread_self()));
        pthread_testcancel();
        CHECK(!sem_post(&block) && !sem_wait(&block));
        CHECK(!pthread_setcancelstate(PTHREAD_CANCEL_ENABLE,&old) && old==PTHREAD_CANCEL_DISABLE);
        pthread_testcancel();
    }
    CHECK(!pthread_setcancelstate(PTHREAD_CANCEL_ENABLE,NULL));
    if (mode==2) {
        CHECK(!pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS,&old) && old==PTHREAD_CANCEL_DEFERRED);
        __atomic_store_n(&spinning,1,__ATOMIC_RELEASE);
        for (;;) { }
    }
    if (mode==3) pthread_once(&once,initialize);
    if (mode==4) {
        CHECK(!pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS,NULL));
        pthread_cancel(pthread_self());
    }
    _Exit(102);
    pthread_cleanup_pop(0);
    pthread_cleanup_pop(0);
    return NULL;
}

int main(void)
{
    CHECK(!sem_init(&ready,0,0) && !sem_init(&block,0,0));
    CHECK(!pthread_key_create(&key,record));
    for (mode=0;mode<5;mode++) {
        n=0;
        pthread_t t;
        CHECK(!pthread_create(&t,NULL,worker,NULL));
        if (mode==2 || mode==3) {
            if (mode==3) CHECK(!sem_wait(&ready));
            else while (!__atomic_load_n(&spinning,__ATOMIC_ACQUIRE)) { }
            CHECK(!pthread_cancel(t));
        }
        void *v;
        CHECK(!pthread_join(t,&v) && v==(mode ? PTHREAD_CANCELED : (void *)marks));
        CHECK(n==(mode==3 ? 5 : 4));
        CHECK(seq[0]==1 && seq[n-3]==3 && seq[n-2]==4 && seq[n-1]==5);
        if (mode==3) CHECK(seq[1]==2 && !pthread_once(&once,initialize) && calls==2);
    }
    CHECK(!pthread_key_delete(key) && !sem_destroy(&ready) && !sem_destroy(&block));
    return 0;
}
