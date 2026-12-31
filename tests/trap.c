/* Force LLVM's stack check to fail while a real stack is still available.
   Run only under our own crt1, in a separate process. */
#include <string.h>
int main(void)
{
    __asm__ volatile ("movq $-1, %%fs:0x70" ::: "memory");
    return (int)strlen("unexpected success");
}
