/* Test the compiler's 16-byte and generic runtime ABIs in the same program. */
#include <stdatomic.h>
#include <threads.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
typedef struct { unsigned long x,y; } pair;
typedef struct { unsigned long x,y,z; } triple;
static _Atomic(pair) a;
static _Atomic(triple) b;
static pair two(unsigned long x) { pair r={x,~x}; return r; }
static triple three(unsigned long x) { triple r={x,~x,x*7}; return r; }

static int add(void *unused)
{
    (void)unused;
    for (int i=0;i<2500;i++) {
        pair x=atomic_load(&a);
        do {
            CHECK(x.x==~x.y);
        } while (!atomic_compare_exchange_weak(&a,&x,two(x.x+1)));
        triple y=atomic_load(&b);
        do {
            CHECK(y.x==~y.y && y.z==y.x*7);
        } while (!atomic_compare_exchange_strong(&b,&y,three(y.x+1)));
    }
    return 0;
}

/* Exercise generic byte copies on both sides of the runtime string
   boundary. These are byte arrays and never become Nitpick strings. */
#define BLOB(N) do { \
    typedef struct { unsigned char bytes[N]; } block; \
    static struct { unsigned char before; _Atomic(block) data; unsigned char after; } box; \
    block in, zero={0}; \
    for (int i=0;i<N;i++) in.bytes[i]=(unsigned char)(i*17+3); \
    box.before=91; box.after=93; \
    atomic_store(&box.data,in); \
    block prior=atomic_exchange(&box.data,zero); \
    for (int i=0;i<N;i++) CHECK(prior.bytes[i]==in.bytes[i]); \
    CHECK(atomic_compare_exchange_strong(&box.data,&zero,in)); \
    prior=atomic_load(&box.data); \
    for (int i=0;i<N;i++) CHECK(prior.bytes[i]==in.bytes[i]); \
    CHECK(box.before==91 && box.after==93); \
} while (0)

int main(void)
{
    BLOB(2047);
    BLOB(2048);
    BLOB(2049);
    CHECK(!atomic_is_lock_free(&a) && !atomic_is_lock_free(&b));
    atomic_store(&a,two(7));
    atomic_store(&b,three(12));
    pair x=two(8);
    triple y=three(11);
    CHECK(!atomic_compare_exchange_strong(&a,&x,two(0)) && x.x==7 && x.y==~7UL);
    CHECK(!atomic_compare_exchange_strong(&b,&y,three(0)) && y.x==12 && y.y==~12UL && y.z==84);
    x=atomic_exchange(&a,two(0));
    y=atomic_exchange_explicit(&b,three(0),memory_order_acq_rel);
    CHECK(x.x==7 && x.y==~7UL && y.x==12 && y.y==~12UL && y.z==84);
    thrd_t t[4];
    for (int i=0;i<4;i++) CHECK(thrd_create(&t[i],add,NULL)==thrd_success);
    for (int i=0;i<4;i++) CHECK(thrd_join(t[i],NULL)==thrd_success);
    x=atomic_load(&a);
    y=atomic_load(&b);
    CHECK(x.x==10000 && x.y==~10000UL);
    CHECK(y.x==10000 && y.y==~10000UL && y.z==70000);
    return 0;
}
