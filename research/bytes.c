/* Local timing harness. Use the same monotonic syscall with each library. */
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static unsigned long now(void)
{
    long ts[2], status;
    __asm__ volatile ("syscall" : "=a"(status) : "a"(228L), "D"(1L), "S"(ts)
                      : "rcx", "r11", "memory");
    if (status) _exit(1);
    return ts[0] * 1000000000UL + ts[1];
}

static char src[65538], dst[65538];
static volatile size_t sink;

static int mixed(void)
{
    /* Replace one of 96 live allocations per operation. Observe its last
       byte before freeing it. Use the same sequence in every process. */
    unsigned char *slots[96] = {0};
    size_t sizes[96] = {0};
    unsigned x = 7;
    unsigned long row[7] = {0, 0, 0, 0, 0, 500000, 0};
    unsigned long start = now();
    for (size_t j = 0; j < row[5]; ++j) {
        x = x * 1664525U + 1013904223U;
        size_t slot = (x >> 16) % 96;
        size_t n = 1 + x % 4096;
        if (slots[slot] && slots[slot][sizes[slot] - 1] != slot) return 6;
        free(slots[slot]);
        unsigned char *p = malloc(n);
        if (!p) return 7;
        p[n - 1] = (unsigned char)slot;
        sizes[slot] = n;
        slots[slot] = p;
    }
    row[6] = now() - start;
    for (size_t i = 0; i < 96; ++i) free(slots[i]);
    return write(1, row, sizeof row) != sizeof row;
}

int main(void)
{
    static const size_t sizes[] = {0, 8, 64, 256, 2047, 2048, 2049, 4096, 65536};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        size_t n = sizes[i];
        size_t reps = 2000000 / (n + 1) + 1000;
        memset(src, 'x', n);
        src[n] = 0;
        for (size_t offset = 0; offset <= 1; ++offset) {
            unsigned long row[7] = {n, offset, reps, 0, 0, 0, 0};
            size_t sum = 0;
            unsigned long start = now();
            for (size_t j = 0; j < reps; ++j) {
                /* A pure declaration can hoist strlen even with -fno-builtin. */
                __asm__ volatile ("" ::: "memory");
                sum += strlen(src);
            }
            row[3] = now() - start;
            sink = sum;
            if (sum != n * reps) return 2;
            dst[offset + n] = 0;
            start = now();
            for (size_t j = 0; j < reps; ++j) {
                __asm__ volatile ("" ::: "memory");
                memcpy(dst + offset, src, n);
            }
            row[4] = now() - start;
            if (memcmp(dst + offset, src, n)) return 3;
            if (n && !offset) {
                /* Observe each address and final byte. Keep the allocation
                   sample long enough even for hot, small reusable objects. */
                row[5] = n >= 65536 ? 5000 : 100000;
                start = now();
                for (size_t j = 0; j < row[5]; ++j) {
                    unsigned char *p = malloc(n);
                    if (!p) return 5;
                    p[n - 1] = (unsigned char)j;
                    __asm__ volatile ("" : : "r"(p) : "memory");
                    free(p);
                }
                row[6] = now() - start;
            }
            if (write(1, row, sizeof row) != sizeof row) return 4;
        }
    }
    return mixed();
}
