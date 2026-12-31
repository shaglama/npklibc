#include <threads.h>
#include <limits.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
#define OK(x) CHECK((x)==thrd_success)
static thread_local int local=23;
static tss_t key;
static mtx_t m;
static cnd_t cv;
static once_flag once=ONCE_FLAG_INIT;
static int first, ready, done, clear, left;
static thrd_t parent;

static void setup(void) { first++; }
static void cleanup(void *arg)
{
    CHECK(tss_get(key)==NULL);
    int *n=arg;
    (*n)++;
    if (*n<TSS_DTOR_ITERATIONS) OK(tss_set(key,n));
}

static int negative(void *arg)
{
    CHECK(local==23 && !thrd_equal(thrd_current(),parent));
    CHECK(!tss_get(key));
    local=97;
    call_once(&once,setup);
    OK(tss_set(key,arg));
    CHECK(tss_get(key)==arg);
    OK(mtx_lock(&m));
    ready=1;
    OK(cnd_signal(&cv));
    while (!done) OK(cnd_wait(&cv,&m));
    OK(mtx_unlock(&m));
    return INT_MIN+17;
}

static int leave(void *unused)
{
    (void)unused;
    call_once(&once,setup);
    thrd_exit(INT_MAX);
}

static int timeout(void *arg)
{
    struct timespec past={0,0};
    CHECK(mtx_trylock(arg)==thrd_busy);
    CHECK(mtx_timedlock(arg,&past)==thrd_timedout);
    return 42;
}

static int detached(void *unused)
{
    (void)unused;
    OK(mtx_lock(&m));
    left=1;
    OK(cnd_signal(&cv));
    OK(mtx_unlock(&m));
    return 0;
}

int main(void)
{
    parent=thrd_current();
    CHECK(thrd_equal(parent,thrd_current()));
    thrd_yield();
    struct timespec tick={0,1000000}, past={0,0};
    CHECK(!thrd_sleep(&tick,NULL));
    OK(mtx_init(&m,mtx_plain));
    OK(cnd_init(&cv));
    OK(tss_create(&key,cleanup));
    OK(mtx_lock(&m));
    CHECK(cnd_timedwait(&cv,&m,&past)==thrd_timedout);
    thrd_t t;
    OK(thrd_create(&t,negative,&clear));
    while (!ready) OK(cnd_wait(&cv,&m));
    CHECK(local==23 && !tss_get(key));
    done=1;
    OK(cnd_broadcast(&cv));
    OK(mtx_unlock(&m));
    int result;
    OK(thrd_join(t,&result));
    CHECK(result==INT_MIN+17 && clear==TSS_DTOR_ITERATIONS);
    tss_delete(key);
    OK(thrd_create(&t,leave,NULL));
    OK(thrd_join(t,&result));
    CHECK(first==1 && result==INT_MAX);
    mtx_t r;
    OK(mtx_init(&r,mtx_timed | mtx_recursive));
    OK(mtx_trylock(&r));
    OK(mtx_timedlock(&r,&past));
    OK(mtx_unlock(&r));
    OK(thrd_create(&t,timeout,&r));
    OK(thrd_join(t,&result));
    CHECK(result==42);
    OK(mtx_unlock(&r));
    mtx_destroy(&r);
    OK(thrd_create(&t,detached,NULL));
    OK(thrd_detach(t));
    OK(mtx_lock(&m));
    while (!left) OK(cnd_wait(&cv,&m));
    OK(mtx_unlock(&m));
    cnd_destroy(&cv);
    mtx_destroy(&m);
    return 0;
}
