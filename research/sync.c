/* All measurements follow a real thread creation, so libc sees a
   multithreaded process even for the uncontended operation loops. */
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <errno.h>
#include <unistd.h>
#include "timer.h"

#define CHECK(e) do { if (!(e)) _exit(__LINE__); } while (0)
enum { CALLS=1000000, PASSES=5000 };
static pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t c=PTHREAD_COND_INITIALIZER;
static pthread_once_t once=PTHREAD_ONCE_INIT;
static int turn, calls;

static void setup(void) { calls++; }
static void *empty(void *p) { return p; }

static void *worker(void *p)
{
    CHECK(!pthread_mutex_lock(&m));
    for (int i=0;i<PASSES;i++) {
        while (!turn) CHECK(!pthread_cond_wait(&c,&m));
        turn=0;
        calls++;
        CHECK(!pthread_cond_signal(&c));
    }
    CHECK(!pthread_mutex_unlock(&m));
    return p;
}

static void add(void)
{
    for (int i=0;i<CALLS/2;i++) {
        CHECK(!pthread_mutex_lock(&m));
        calls++;
        CHECK(!pthread_mutex_unlock(&m));
    }
}

static void *compete(void *p)
{
    CHECK(!pthread_mutex_lock(&m));
    turn=1;
    CHECK(!pthread_cond_signal(&c));
    while (turn) CHECK(!pthread_cond_wait(&c,&m));
    CHECK(!pthread_mutex_unlock(&m));
    add();
    return p;
}

int main(void)
{
    unsigned long row[10]={PASSES,CALLS};
    pthread_t t;
    CHECK(!pthread_create(&t,NULL,empty,NULL) && !pthread_join(t,NULL));
    CHECK(!pthread_once(&once,setup));
    unsigned long start=now();
    for (int i=0;i<CALLS;i++) CHECK(!pthread_mutex_lock(&m) && !pthread_mutex_unlock(&m));
    row[2]=now()-start;
    CHECK(!pthread_mutex_lock(&m));
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(pthread_mutex_trylock(&m)==EBUSY);
    row[3]=now()-start;
    CHECK(!pthread_mutex_unlock(&m));
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(!pthread_once(&once,setup));
    row[4]=now()-start;
    CHECK(calls==1);
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(!pthread_cond_signal(&c));
    row[5]=now()-start;

    pthread_mutexattr_t a;
    pthread_mutex_t r;
    CHECK(!pthread_mutexattr_init(&a) && !pthread_mutexattr_settype(&a,PTHREAD_MUTEX_RECURSIVE));
    CHECK(!pthread_mutex_init(&r,&a) && !pthread_mutexattr_destroy(&a));
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(!pthread_mutex_lock(&r) && !pthread_mutex_unlock(&r));
    row[6]=now()-start;
    CHECK(!pthread_mutex_lock(&r));
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(!pthread_mutex_lock(&r) && !pthread_mutex_unlock(&r));
    row[7]=now()-start;
    CHECK(!pthread_mutex_unlock(&r) && !pthread_mutex_destroy(&r));

    CHECK(!pthread_mutex_lock(&m));
    CHECK(!pthread_create(&t,NULL,worker,NULL));
    start=now();
    for (int i=0;i<PASSES;i++) {
        turn=1;
        CHECK(!pthread_cond_signal(&c));
        while (turn) CHECK(!pthread_cond_wait(&c,&m));
    }
    row[8]=now()-start;
    CHECK(calls==PASSES+1 && !pthread_mutex_unlock(&m) && !pthread_join(t,NULL));
    calls=0;
    CHECK(!pthread_mutex_lock(&m) && !pthread_create(&t,NULL,compete,NULL));
    while (!turn) CHECK(!pthread_cond_wait(&c,&m));
    start=now();
    turn=0;
    CHECK(!pthread_cond_signal(&c) && !pthread_mutex_unlock(&m));
    add();
    CHECK(!pthread_join(t,NULL));
    row[9]=now()-start;
    CHECK(calls==CALLS);
    return write(1,row,sizeof row)!=sizeof row;
}
