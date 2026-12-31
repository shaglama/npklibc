/* Local timing harness. Use the same monotonic syscall with each library. */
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

int main(void)
{
    static const size_t sizes[] = {0, 8, 64, 256, 2047, 2048, 2049, 4096, 65536};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        size_t n = sizes[i];
        size_t reps = 2000000 / (n + 1) + 1000;
        memset(src, 'x', n);
        src[n] = 0;
        for (size_t offset = 0; offset <= 1; ++offset) {
            unsigned long row[5] = {n, offset, reps, 0, 0};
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
            if (write(1, row, sizeof row) != sizeof row) return 4;
        }
    }
    return 0;
}
