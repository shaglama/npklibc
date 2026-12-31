/* Function-like macros must also permit taking the actual addresses. */
#include <stdatomic.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
int main(void)
{
    void (*volatile thread)(memory_order)=atomic_thread_fence;
    void (*volatile handler)(memory_order)=atomic_signal_fence;
    _Bool (*volatile take)(volatile atomic_flag *)=atomic_flag_test_and_set;
    _Bool (*volatile attempt)(volatile atomic_flag *,memory_order)=atomic_flag_test_and_set_explicit;
    void (*volatile clear)(volatile atomic_flag *)=atomic_flag_clear;
    void (*volatile release)(volatile atomic_flag *,memory_order)=atomic_flag_clear_explicit;
    volatile atomic_flag f=ATOMIC_FLAG_INIT;
    CHECK(!take(&f));
    CHECK(attempt(&f,memory_order_acquire));
    release(&f,memory_order_release);
    CHECK(!atomic_flag_test_and_set(&f));
    clear(&f);
    CHECK(!attempt(&f,memory_order_seq_cst));
    atomic_flag_clear(&f);
    CHECK(!take(&f));
    thread(memory_order_seq_cst);
    handler(memory_order_acquire);
    return 0;
}
