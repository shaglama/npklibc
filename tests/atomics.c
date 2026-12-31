#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <threads.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
static atomic_uint state, count;
static atomic_flag gate=ATOMIC_FLAG_INIT;
static int payload, protected;
enum { N=10000 };

static int worker(void *unused)
{
    (void)unused;
    for (int i=1;i<=N;i++) {
        while (atomic_load_explicit(&state,memory_order_acquire)!=1) thrd_yield();
        CHECK(payload==i);
        atomic_store_explicit(&state,0,memory_order_release);
        atomic_fetch_add_explicit(&count,1,memory_order_relaxed);
        while (atomic_flag_test_and_set_explicit(&gate,memory_order_acquire)) thrd_yield();
        protected++;
        atomic_flag_clear_explicit(&gate,memory_order_release);
    }
    return -8;
}

/* Sequential consistency forbids both loads seeing the initial zero. */
static atomic_int x,y;
static pthread_barrier_t phase;
static int observed;
static void meet(void)
{
    int r=pthread_barrier_wait(&phase);
    CHECK(!r || r==PTHREAD_BARRIER_SERIAL_THREAD);
}

static int exchange(void *unused)
{
    (void)unused;
    for (int i=0;i<512;i++) {
        meet();
        atomic_store(&x,1);
        observed=atomic_load(&y);
        meet();
    }
    return 0;
}

static void ordering(void)
{
    thrd_t peer;
    CHECK(!pthread_barrier_init(&phase,NULL,2));
    CHECK(thrd_create(&peer,exchange,NULL)==thrd_success);
    for (int i=0;i<512;i++) {
        atomic_store(&x,0);
        atomic_store(&y,0);
        meet();
        atomic_store(&y,1);
        int mine=atomic_load(&x);
        meet();
        CHECK(mine || observed);
    }
    CHECK(thrd_join(peer,NULL)==thrd_success);
    CHECK(!pthread_barrier_destroy(&phase));
}

int main(void)
{
    ordering();
    atomic_int a[2];
    int n=0;
    atomic_init(&a[n++],3);
    CHECK(n==1 && atomic_is_lock_free(a));
    CHECK(atomic_fetch_add(a,4)==3);
    CHECK(atomic_fetch_sub_explicit(a,2,memory_order_acq_rel)==7);
    CHECK(atomic_fetch_or(a,2)==5 && atomic_fetch_xor(a,4)==7 && atomic_fetch_and(a,1)==3);
    int expected=5;
    CHECK(!atomic_compare_exchange_strong(a,&expected,9) && expected==1);
    while (!atomic_compare_exchange_weak_explicit(a,&expected,7,memory_order_release,memory_order_relaxed))
        CHECK(expected==1);
    CHECK(atomic_exchange(a,11)==7 && atomic_load(a)==11);
    CHECK(atomic_flag_test_and_set(&gate)==0 && atomic_flag_test_and_set(&gate)!=0);
    atomic_flag_clear(&gate);
    atomic_thread_fence(memory_order_seq_cst);
    atomic_signal_fence(memory_order_acquire);
    int data[2];
    _Atomic(int *) p;
    atomic_init(&p,data);
    CHECK(atomic_exchange(&p,data+1)==data && atomic_load(&p)==data+1);
#ifdef NPK
    /* Check element-sized increments independently of the host header. */
    CHECK(atomic_fetch_sub(&p,1)==data+1 && atomic_load(&p)==data);
    CHECK(atomic_fetch_add(&p,1)==data && atomic_load(&p)==data+1);
#endif
    atomic_uint_least16_t word;
    atomic_init(&word,UINT16_MAX);
    CHECK(atomic_fetch_add(&word,1)==UINT16_MAX && atomic_load(&word)==0);
    CHECK(kill_dependency(11)==11);
    thrd_t t;
    CHECK(thrd_create(&t,worker,NULL)==thrd_success);
    for (int i=1;i<=N;i++) {
        while (atomic_load_explicit(&state,memory_order_acquire)) thrd_yield();
        payload=i;
        atomic_store_explicit(&state,1,memory_order_release);
        atomic_fetch_add(&count,1);
        while (atomic_flag_test_and_set(&gate)) thrd_yield();
        protected++;
        atomic_flag_clear(&gate);
    }
    CHECK(thrd_join(t,NULL)==thrd_success);
    CHECK(atomic_load(&count)==2*N && protected==2*N && !atomic_load(&state));
    return 0;
}
