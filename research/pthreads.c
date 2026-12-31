/* Include scheduling and kernel exit in the round trip. One logical CPU,
   one warm-up process per library and identical caller code. */
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <unistd.h>
#include "timer.h"

static _Thread_local volatile int tag=23;
static pthread_t (*volatile self_call)(void)=pthread_self;
static void *(*volatile get_call)(pthread_key_t)=pthread_getspecific;
static volatile pthread_t sink;
static int a,b;

static void *worker(void *arg)
{
    if (tag!=23) _exit(2);
    tag=42;
    return arg;
}

int main(void)
{
    unsigned long row[6]={1000,2000000,0,0,0,0};
    pthread_key_t k;
    if (pthread_key_create(&k,NULL) || pthread_setspecific(k,&a)) return 3;
    unsigned long begin=now();
    for (unsigned long i=0;i<row[0];i++) {
        pthread_t t;
        void *value=NULL;
        if (pthread_create(&t,NULL,worker,&a) || pthread_join(t,&value) || value!=&a) return 4;
    }
    row[2]=now()-begin;
    if (tag!=23) return 5;
    begin=now();
    for (unsigned long i=0;i<row[1];i++) sink=self_call();
    row[3]=now()-begin;
    if (!pthread_equal(sink,pthread_self())) return 6;
    begin=now();
    for (unsigned long i=0;i<row[1];i++) if (get_call(k)!=&a) return 7;
    row[4]=now()-begin;
    begin=now();
    for (unsigned long i=0;i<row[1];i++) {
        int *value=i&1 ? &b : &a;
        if (pthread_setspecific(k,value) || pthread_getspecific(k)!=value) return 8;
    }
    row[5]=now()-begin;
    if (pthread_key_delete(k)) return 9;
    return write(1,row,sizeof row)!=sizeof row;
}
