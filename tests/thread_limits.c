/* Local policies and resource limits. Some diagnostics deliberately use
   expired handles, which are outside the portable pthread contract. */
#define _GNU_SOURCE
#include <pthread.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <sys/resource.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
static pthread_key_t keys[PTHREAD_KEYS_MAX];
static int ready[2], proceed[2], token;
static _Thread_local int marker=37;
static int destroyed;
extern int __cxa_thread_atexit_impl(void (*)(void *),void *,void *);

static void tls_destructor(void *arg)
{
    CHECK(arg==&marker && marker==38);
    marker=39;
}

static void key_destructor(void *arg)
{
    CHECK(arg==&token && marker==39 && !pthread_getspecific(keys[0]));
    destroyed++;
}

static void *inspect(void *arg)
{
    pthread_attr_t a;
    pthread_t me=pthread_self();
    int mode;
    size_t n,g;
    void *base;
    CHECK(!pthread_getattr_np(me,&a));
    CHECK(!pthread_attr_getdetachstate(&a,&mode) && mode==PTHREAD_CREATE_JOINABLE);
    CHECK(!pthread_attr_getstack(&a,&base,&n) && n==69632);
    CHECK(!pthread_attr_getguardsize(&a,&g) && g==8192);
    CHECK((unsigned long)&a>=(unsigned long)base && (unsigned long)&a<(unsigned long)base+n);
    if (arg) *((volatile char *)base-8192)=1;
    CHECK(!pthread_attr_destroy(&a));
    sigset_t mask;
    CHECK(!sigprocmask(SIG_SETMASK,NULL,&mask) && sigismember(&mask,SIGUSR1)==1);
    CHECK(!sigismember(&mask,SIGUSR2));
    CHECK(!pthread_setspecific(keys[0],&token));
    CHECK(!__cxa_thread_atexit_impl(tls_destructor,&marker,NULL));
    marker++;
    return &token;
}

static void *forbidden(void *arg)
{
    (void)arg;
    _Exit(120);
}

static void *paused(void *arg)
{
    char c;
    CHECK(write(ready[1],"!",1)==1 && read(proceed[0],&c,1)==1);
    return arg;
}

static void *fast(void *arg)
{
    CHECK(!pthread_setspecific(keys[PTHREAD_KEYS_MAX-1],arg));
    CHECK(pthread_getspecific(keys[PTHREAD_KEYS_MAX-1])==arg);
    CHECK(write(ready[1],"!",1)==1);
    return arg;
}

static unsigned long slot,stack_low;
static void *reused(void *arg)
{
    pthread_attr_t a;
    void *base;
    size_t n;
    CHECK(!pthread_getattr_np(pthread_self(),&a));
    CHECK(!pthread_attr_getstack(&a,&base,&n) && n==8388608);
    CHECK(!pthread_attr_destroy(&a));
    if (slot) CHECK(slot==(unsigned long)&marker && stack_low==(unsigned long)base);
    volatile unsigned char *middle=(volatile unsigned char *)base+n/2;
    CHECK(*middle==0);
    *middle=0x75;
    slot=(unsigned long)&marker;
    stack_low=(unsigned long)base;
    CHECK(marker==37 && !errno && !pthread_getspecific(keys[0]));
    CHECK(!pthread_setspecific(keys[0],arg));
    CHECK(!__cxa_thread_atexit_impl(tls_destructor,&marker,NULL));
    marker++;
    errno=ERANGE;
    return arg;
}

static void reuse(void)
{
    CHECK(!pthread_key_create(keys,key_destructor));
    pthread_t old=0;
    for (int i=0;i<64;i++) {
        pthread_t t;
        CHECK(!pthread_create(&t,NULL,reused,&token));
        CHECK(!pthread_equal(t,old));
        if (old) CHECK(pthread_detach(old)==ESRCH);
        if (i&1) {
            /* The record stays joinable after kernel exit. Confirm exit
               so this takes the late-detach path on every scheduler. */
            pthread_attr_t a;
            int rc;
            while (!(rc=pthread_getattr_np(t,&a))) CHECK(!pthread_attr_destroy(&a));
            CHECK(rc==ESRCH && !pthread_detach(t));
        } else {
            void *out=NULL;
            CHECK(!pthread_join(t,&out) && out==&token);
        }
        CHECK(destroyed==i+1);
        old=t;
    }
    CHECK(!pthread_key_delete(keys[0]));
}

static void churn(pthread_attr_t *a)
{
    pthread_t t,old=0;
    for (int i=0;i<640;i++) {
        int mode=i%3;
        CHECK(!pthread_attr_setdetachstate(a,mode==2 ? PTHREAD_CREATE_DETACHED : PTHREAD_CREATE_JOINABLE));
        CHECK(!pthread_create(&t,a,fast,&token));
        CHECK(!pthread_equal(t,old));
        old=t;
        char c;
        CHECK(read(ready[0],&c,1)==1);
        if (!mode) {
            void *value=NULL;
            CHECK(!pthread_join(t,&value) && value==&token);
            CHECK(pthread_join(t,NULL)==ESRCH);
        }
        if (mode==1) CHECK(!pthread_detach(t));
    }
}

int main(int argc, char **argv)
{
    if (argc>1 && *argv[1]=='r') { reuse(); return 0; }
    int fault=argc>1 && *argv[1]=='g';
    CHECK(!pipe(ready) && !pipe(proceed));
    errno=EDOM;
    CHECK(sysconf(_SC_THREAD_DESTRUCTOR_ITERATIONS)==PTHREAD_DESTRUCTOR_ITERATIONS);
    CHECK(sysconf(_SC_THREAD_KEYS_MAX)==PTHREAD_KEYS_MAX);
    CHECK(sysconf(_SC_THREAD_STACK_MIN)==PTHREAD_STACK_MIN);
    CHECK(sysconf(_SC_THREAD_THREADS_MAX)==-1 && errno==EDOM);
    CHECK(pthread_join(pthread_self(),NULL)==EDEADLK);
    CHECK(pthread_detach(0)==ESRCH);
    pthread_attr_t a;
    CHECK(!pthread_attr_init(&a));
    CHECK(pthread_attr_setstacksize(&a,PTHREAD_STACK_MIN-1)==EINVAL);
    CHECK(pthread_attr_setstacksize(&a,(size_t)-1)==EINVAL);
    CHECK(pthread_attr_setstack(&a,&token,1)==EINVAL);
    CHECK(pthread_attr_setguardsize(&a,(size_t)-1)==EINVAL);
    CHECK(pthread_attr_setdetachstate(&a,2)==EINVAL);
    CHECK(pthread_attr_setinheritsched(&a,3)==EINVAL);
    CHECK(pthread_attr_setscope(&a,PTHREAD_SCOPE_PROCESS)==ENOTSUP);
    CHECK(pthread_attr_setscope(&a,-1)==EINVAL);
    CHECK(pthread_attr_setschedpolicy(&a,-2)==EINVAL);
    struct sched_param p={1};
    CHECK(pthread_attr_setschedparam(&a,&p)==EINVAL);
    CHECK(!pthread_attr_setstacksize(&a,65537));
    CHECK(!pthread_attr_setguardsize(&a,4097));
    CHECK(!pthread_attr_setschedpolicy(&a,SCHED_FIFO));
    CHECK(!pthread_attr_setinheritsched(&a,PTHREAD_EXPLICIT_SCHED));
    /* No valid FIFO priority has been supplied. The child must not enter C. */
    pthread_t t=0;
    errno=EDOM;
    int rc=pthread_create(&t,&a,forbidden,NULL);
    CHECK((rc==EINVAL || rc==EPERM) && !t && errno==EDOM);
    CHECK(!pthread_attr_setinheritsched(&a,PTHREAD_INHERIT_SCHED));

    for (int i=0;i<PTHREAD_KEYS_MAX;i++)
        CHECK(!pthread_key_create(keys+i,i==0 ? key_destructor : NULL));
    pthread_key_t extra;
    CHECK(pthread_key_create(&extra,NULL)==EAGAIN);
    CHECK(pthread_setspecific(PTHREAD_KEYS_MAX,&token)==EINVAL);
    CHECK(pthread_key_delete(PTHREAD_KEYS_MAX)==EINVAL);
    sigset_t mask,old;
    CHECK(!sigemptyset(&mask) && !sigaddset(&mask,SIGUSR1));
    CHECK(!sigprocmask(SIG_SETMASK,&mask,&old));
    CHECK(!pthread_create(&t,&a,inspect,fault ? &token : NULL));
    CHECK(!sigprocmask(SIG_SETMASK,&old,&mask));
    CHECK(sigismember(&mask,SIGUSR1)==1 && !sigismember(&mask,SIGUSR2));
    CHECK(!pthread_join(t,NULL) && destroyed==1 && marker==37);
    CHECK(!pthread_create(&t,&a,paused,&token));
    char c;
    CHECK(read(ready[0],&c,1)==1);
    CHECK(!pthread_detach(t));
    CHECK(pthread_detach(t)==EINVAL && pthread_join(t,NULL)==EINVAL);
    CHECK(write(proceed[1],"!",1)==1);
    struct rlimit budget={12UL<<20,12UL<<20};
    CHECK(!setrlimit(RLIMIT_AS,&budget));
    churn(&a);
    CHECK(!pthread_attr_destroy(&a));

    /* Exhaust address space. A failed create must leave the handle alone. */
    struct rlimit limit={1,1};
    CHECK(!setrlimit(RLIMIT_AS,&limit));
    t=123;
    errno=EDOM;
    CHECK(pthread_create(&t,NULL,forbidden,NULL)==EAGAIN && t==123 && errno==EDOM);
    CHECK(pthread_setspecific(keys[0],&token)==ENOMEM && errno==EDOM);
    CHECK(!pthread_setspecific(keys[0],NULL));
    for (int i=0;i<PTHREAD_KEYS_MAX;i++) CHECK(!pthread_key_delete(keys[i]));
    return 0;
}
