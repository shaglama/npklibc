/* Run twice to see the same offsets at different addresses. */
#include <stdio.h>
#include <stdint.h>

extern const unsigned char __ehdr_start[];
static int count;
static _Thread_local int *volatile counter=&count;
static void increment(void) { ++*counter; }
static void (*volatile action)(void)=increment;

__attribute__((constructor)) static void setup(void) { action(); }

int main(void)
{
    action();
    printf("base %p  counter +0x%lx  value %d\n", (void *)__ehdr_start,
           (unsigned long)((uintptr_t)counter-(uintptr_t)__ehdr_start), *counter);
    return *counter!=2;
}
