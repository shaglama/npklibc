#ifndef NPK_BENCH_CLOCK_ID
#define NPK_BENCH_CLOCK_ID 1L  /* CLOCK_MONOTONIC */
#endif

static unsigned long now(void)
{
    long ts[2], status;
    __asm__ volatile ("syscall" : "=a"(status) : "a"(228L), "D"(NPK_BENCH_CLOCK_ID), "S"(ts)
                      : "rcx", "r11", "memory");
    if (status) _exit(1);
    return ts[0] * 1000000000UL + ts[1];
}
