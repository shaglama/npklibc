/* Shared checks. A pipe holds the winning initializer until all callers
   have arrived. No call may observe an incomplete object. */
#define _GNU_SOURCE
#include <pthread.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) _Exit(__LINE__); } while (0)
enum { N=12, ROUNDS=4000 };
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t begin=PTHREAD_ONCE_INIT, inner=PTHREAD_ONCE_INIT;
static int count, calls, data[257], arrived[2], release[2];

static void nested(void) { data[0]=29; }
static void setup(void)
{
    char c;
    CHECK(read(release[0],&c,1)==1);
    CHECK(!pthread_once(&inner,nested));
    for (int i=1;i<=256;i++) data[i]=data[i-1]+7;
    CHECK(!pthread_mutex_lock(&lock));
    calls++;
    CHECK(!pthread_mutex_unlock(&lock));
}

static void *run(void *arg)
{
    CHECK(write(arrived[1],"!",1)==1);
    CHECK(!pthread_once(&begin,setup));
    for (int i=0;i<=256;i++) CHECK(data[i]==29+7*i);
    for (int i=0;i<ROUNDS;i++) {
        CHECK(!pthread_once(&begin,setup));
        CHECK(!pthread_mutex_lock(&lock));
        count++;
        CHECK(!pthread_mutex_unlock(&lock));
    }
    return arg;
}

static void *foreign(void *arg)
{
    pthread_mutex_t *m=arg;
    errno=ERANGE;
    CHECK(pthread_mutex_trylock(m)==EBUSY);
    CHECK(pthread_mutex_unlock(m)==EPERM);
    CHECK(errno==ERANGE);
    return NULL;
}

static void inspect(int kind)
{
    pthread_mutexattr_t a;
    pthread_mutex_t m;
    pthread_t t;
    int v;
    CHECK(!pthread_mutexattr_init(&a));
    CHECK(!pthread_mutexattr_gettype(&a,&v) && v==PTHREAD_MUTEX_DEFAULT);
    CHECK(!pthread_mutexattr_getpshared(&a,&v) && v==PTHREAD_PROCESS_PRIVATE);
    CHECK(!pthread_mutexattr_setpshared(&a,PTHREAD_PROCESS_PRIVATE));
    CHECK(!pthread_mutexattr_getprotocol(&a,&v) && v==PTHREAD_PRIO_NONE);
    CHECK(!pthread_mutexattr_setprotocol(&a,PTHREAD_PRIO_NONE));
    CHECK(!pthread_mutexattr_getrobust(&a,&v) && v==PTHREAD_MUTEX_STALLED);
    CHECK(!pthread_mutexattr_settype(&a,kind));
    CHECK(!pthread_mutexattr_gettype(&a,&v) && v==kind);
    CHECK(!pthread_mutex_init(&m,&a));
    CHECK(!pthread_mutexattr_destroy(&a));
    CHECK(!pthread_mutex_lock(&m));
    if (kind==PTHREAD_MUTEX_RECURSIVE) {
        CHECK(!pthread_mutex_trylock(&m) && !pthread_mutex_lock(&m));
        CHECK(!pthread_mutex_unlock(&m) && !pthread_mutex_unlock(&m));
    } else {
        CHECK(pthread_mutex_trylock(&m)==EBUSY);
        CHECK(pthread_mutex_lock(&m)==EDEADLK);
    }
    CHECK(!pthread_create(&t,NULL,foreign,&m));
    CHECK(!pthread_join(t,NULL));
    CHECK(!pthread_mutex_unlock(&m));
    CHECK(pthread_mutex_unlock(&m)==EPERM);
    CHECK(!pthread_mutex_trylock(&m));
    CHECK(!pthread_mutex_unlock(&m) && !pthread_mutex_destroy(&m));
}

int main(void)
{
    inspect(PTHREAD_MUTEX_RECURSIVE);
    inspect(PTHREAD_MUTEX_ERRORCHECK);
    CHECK(!pipe(arrived) && !pipe(release));
    pthread_t t[N];
    for (int i=0;i<N;i++) CHECK(!pthread_create(t+i,NULL,run,data+i));
    char c;
    for (int i=0;i<N;i++) CHECK(read(arrived[0],&c,1)==1);
    CHECK(write(release[1],"r",1)==1);
    for (int i=0;i<N;i++) {
        void *v=NULL;
        CHECK(!pthread_join(t[i],&v) && v==data+i);
    }
    CHECK(calls==1 && count==N*ROUNDS);
    CHECK(!pthread_mutex_trylock(&lock) && pthread_mutex_trylock(&lock)==EBUSY);
    CHECK(!pthread_mutex_unlock(&lock) && !pthread_mutex_destroy(&lock));
    return 0;
}
