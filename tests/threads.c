/* Shared pthread workload. All output from workers goes through descriptors.
   Joining publishes the remaining results to the parent. */
#define _GNU_SOURCE
#include <pthread.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <sys/mman.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
static pthread_key_t key, other;
static pthread_t original;
static int ready[2], start[2];
static _Thread_local int local=17;
static _Thread_local unsigned char tail[2051];

struct job {
    int index, n, called, done;
    pthread_t self;
    uintptr_t sp, slot;
};
static struct job jobs[16];
static void send(int *p) { CHECK(write(p[1],"!",1)==1); }
static void receive(int *p) { char c; CHECK(read(p[0],&c,1)==1 && c=='!'); }

static void destroy(void *arg)
{
    struct job *j=arg;
    CHECK(!pthread_getspecific(key));
    CHECK(pthread_equal(j->self,pthread_self()));
    CHECK(local==j->index && tail[2050]==j->index);
    if (++j->called < j->n) CHECK(!pthread_setspecific(key,j));
}

static void *compute(void *arg)
{
    struct job *j=arg;
    int probe;
    j->sp=(uintptr_t)&probe;
    j->slot=(uintptr_t)&local;
    j->self=pthread_self();
    CHECK(!pthread_equal(original,j->self));
    CHECK(local==17 && !tail[2050] && !pthread_getspecific(key));
    local=j->index;
    tail[2050]=j->index;
    errno=EDOM;
    CHECK(!pthread_setspecific(key,j) && pthread_getspecific(key)==j);
    CHECK(!pthread_setspecific(other,j) && !pthread_setspecific(other,NULL));
    CHECK(!pthread_getspecific(other) && errno==EDOM);
    send(ready);
    receive(start);
    CHECK(pthread_getspecific(key)==j && local==j->index && errno==EDOM);
    j->done=1;
    if (j->index&1) pthread_exit(j);
    return j;
}

static void batch(void)
{
    pthread_t threads[16];
    for (int i=0;i<16;i++) {
        jobs[i].index=i+1;
        jobs[i].n=1+i%4;
        CHECK(!pthread_create(&threads[i],NULL,compute,&jobs[i]));
    }
    for (int i=0;i<16;i++) receive(ready);
    CHECK(local==17 && !tail[2050] && pthread_getspecific(key)==&local);
    for (int i=0;i<16;i++) {
        CHECK(pthread_equal(threads[i],jobs[i].self));
        for (int k=0;k<i;k++) {
            CHECK(!pthread_equal(threads[i],threads[k]));
            CHECK(jobs[i].slot!=jobs[k].slot && jobs[i].sp!=jobs[k].sp);
        }
        send(start);
    }
    for (int i=15;i>=0;i--) {
        void *result=NULL;
        CHECK(!pthread_join(threads[i],&result));
        CHECK(result==&jobs[i] && jobs[i].done && jobs[i].called==jobs[i].n);
    }
}

static void *nested(void *arg)
{
    pthread_t child;
    void *result=NULL;
    CHECK(!pthread_create(&child,NULL,compute,arg));
    CHECK(!pthread_join(child,&result) && result==arg);
    return arg;
}

static void *short_job(void *arg)
{
    CHECK(!pthread_equal(pthread_self(),original));
    CHECK(local==17 && !tail[2050] && errno==0);
    local=55;
    tail[2050]=1;
    errno=EDOM;
    return arg;
}

/* Multiple parents create and join concurrently, while sharing the key
   table. The parent must see its own binding after the child exits. */
static void *parent(void *arg)
{
    for (int i=0;i<24;i++) {
        pthread_key_t k;
        pthread_t child;
        void *value=NULL;
        CHECK(!pthread_key_create(&k,NULL));
        CHECK(!pthread_setspecific(k,arg));
        CHECK(!pthread_create(&child,NULL,short_job,arg));
        CHECK(!pthread_join(child,&value) && value==arg);
        CHECK(pthread_getspecific(k)==arg);
        CHECK(!pthread_key_delete(k));
    }
    return arg;
}

static void attributes(void)
{
    pthread_attr_t a;
    struct sched_param p={0};
    int v;
    size_t n;
    CHECK(!pthread_attr_init(&a));
    CHECK(!pthread_attr_getdetachstate(&a,&v) && v==PTHREAD_CREATE_JOINABLE);
    CHECK(!pthread_attr_getstacksize(&a,&n) && n>=(size_t)PTHREAD_STACK_MIN);
    CHECK(!pthread_attr_getguardsize(&a,&n) && n>=4096);
    CHECK(!pthread_attr_getscope(&a,&v) && v==PTHREAD_SCOPE_SYSTEM);
    CHECK(!pthread_attr_setscope(&a,PTHREAD_SCOPE_SYSTEM));
    CHECK(!pthread_attr_setinheritsched(&a,PTHREAD_INHERIT_SCHED));
    CHECK(!pthread_attr_getinheritsched(&a,&v) && v==PTHREAD_INHERIT_SCHED);
    CHECK(!pthread_attr_setschedpolicy(&a,SCHED_OTHER));
    CHECK(!pthread_attr_getschedpolicy(&a,&v) && v==SCHED_OTHER);
    CHECK(!pthread_attr_setschedparam(&a,&p));
    CHECK(!pthread_attr_getschedparam(&a,&p) && p.sched_priority==0);
    CHECK(!pthread_attr_setguardsize(&a,8192));
    CHECK(!pthread_attr_getguardsize(&a,&n) && n==8192);
    CHECK(!pthread_attr_setstacksize(&a,262144));
    CHECK(!pthread_attr_getstacksize(&a,&n) && n==262144);
    CHECK(!pthread_attr_setinheritsched(&a,PTHREAD_EXPLICIT_SCHED));
    pthread_t th;
    CHECK(!pthread_create(&th,&a,short_job,NULL) && !pthread_join(th,NULL));
    CHECK(!pthread_attr_destroy(&a));

    /* The library borrows this stack and must leave both ends mapped. */
    char *stack=mmap(NULL,262144,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    CHECK(stack!=MAP_FAILED && !pthread_attr_init(&a));
    CHECK(!pthread_attr_setstack(&a,stack,262144));
    void *base=NULL;
    CHECK(!pthread_attr_getstack(&a,&base,&n) && base==stack && n==262144);
    struct job j={.index=7,.n=3};
    CHECK(!pthread_create(&th,&a,compute,&j));
    CHECK(!pthread_attr_destroy(&a));
    receive(ready);
    send(start);
    CHECK(!pthread_join(th,NULL) && j.called==3);
    CHECK(j.sp>=(uintptr_t)stack && j.sp<(uintptr_t)stack+262144);
    *(volatile char *)stack=1;
    *(volatile char *)(stack+262143)=2;
    CHECK(!munmap(stack,262144));
}

static void *detached(void *arg)
{
    if (arg) CHECK(!pthread_detach(pthread_self()));
    send(ready);
    return NULL;
}

int main(void)
{
    original=pthread_self();
    CHECK(pthread_equal(original,pthread_self()));
    CHECK(!pipe(ready) && !pipe(start));
    CHECK(!pthread_key_create(&key,destroy) && !pthread_key_create(&other,NULL));
    CHECK(!pthread_setspecific(key,&local));
    batch();
    pthread_t parents[6];
    for (int i=0;i<6;i++) CHECK(!pthread_create(parents+i,NULL,parent,&jobs[i]));
    for (int i=0;i<6;i++) CHECK(!pthread_join(parents[i],NULL));
    attributes();
    struct job j={.index=6,.n=3};
    pthread_t t;
    CHECK(!pthread_create(&t,NULL,nested,&j));
    receive(ready);
    send(start);
    void *result=NULL;
    CHECK(!pthread_join(t,&result) && result==&j && j.called==3);
    CHECK(!pthread_key_delete(key) && !pthread_key_delete(other));
    pthread_attr_t a;
    CHECK(!pthread_attr_init(&a));
    CHECK(!pthread_attr_setdetachstate(&a,PTHREAD_CREATE_DETACHED));
    int state;
    CHECK(!pthread_attr_getdetachstate(&a,&state) && state==PTHREAD_CREATE_DETACHED);
    CHECK(!pthread_create(&t,&a,detached,NULL));
    receive(ready);
    CHECK(!pthread_attr_destroy(&a));
    CHECK(!pthread_create(&t,NULL,detached,&local));
    receive(ready);
    for (int i=0;i<96;i++) {
        CHECK(!pthread_create(&t,NULL,short_job,&local));
        if (i&1) CHECK(!pthread_detach(t));
        else CHECK(!pthread_join(t,&result) && result==&local);
    }
    CHECK(write(1,"threads ok\n",11)==11);
    return 0;
}
