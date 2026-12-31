/* A call site for the overflow case in tests/heap.c. Expect status 0. */
#include <stdint.h>
#include <stdlib.h>
int main(void)
{
    volatile size_t n = SIZE_MAX;
    return calloc(n / 2 + 1, 2) != NULL;
}
