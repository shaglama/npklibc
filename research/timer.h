static unsigned long now(void)
{
    long ts[2], status;
    __asm__ volatile ("syscall" : "=a"(status) : "a"(228L), "D"(1L), "S"(ts)
                      : "rcx", "r11", "memory");
    if (status) _exit(1);
    return ts[0] * 1000000000UL + ts[1];
}
