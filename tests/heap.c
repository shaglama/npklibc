#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

static unsigned seed = 7;
static unsigned next(void) { seed = seed * 1664525U + 1013904223U; return seed ^ (seed >> 16); }
static unsigned char *live[96];
static size_t sizes[96];

static int trace(void)
{
    static const size_t special[] = {1, 8, 15, 16, 17, 31, 32, 33, 2047, 2048, 2049,
                                    4095, 4096, 4097, 65535, 65536, 65537, 262144};
    for (unsigned k = 0; k < 12000; k++) {
        unsigned i = next() % 96;
        unsigned char *p = live[i];
        size_t old = sizes[i];
        for (size_t j = 0; j < old; j++) CHECK(p[j] == (unsigned char)(i + j));
        if (p && (next() >> 30) == 0) {
            free(p);
            live[i] = NULL;
            sizes[i] = 0;
            continue;
        }
        size_t n = (next() >> 30) ? 1 + next() % 4000 : special[next() % 18];
        unsigned char *q = realloc(p, n);
        CHECK(q && (uintptr_t)q % _Alignof(max_align_t) == 0);
        for (size_t j = 0; j < old && j < n; j++) CHECK(q[j] == (unsigned char)(i + j));
        for (size_t j = 0; j < n; j++) q[j] = (unsigned char)(i + j);
        live[i] = q;
        sizes[i] = n;
    }
    for (unsigned i = 0; i < 96; i++) free(live[i]);
    return 0;
}

int main(int argc, char **argv)
{
    volatile size_t huge = SIZE_MAX;
    if (argc > 1 && argv[1][0] == 'l') {
        char *p = malloc(128);
        CHECK(p);
        p[0] = 'x';
        CHECK(!realloc(p, 128UL << 20) && errno == ENOMEM && p[0] == 'x');
        free(p);
        return 0;
    }
    if (argc > 1 && argv[1][0] == 'p') {
        /* Local policy. musl 1.2.5 sets errno on bad alignment. */
        void *bad = NULL;
        errno = EDOM;
        CHECK(posix_memalign(&bad, 24, 10) == EINVAL && errno == EDOM);
        CHECK(posix_memalign(&bad, 64, huge) == ENOMEM && !bad && errno == EDOM);
        /* C17 7.22.3.1 (DR 460): size need not be a multiple of alignment. */
        void *aa = aligned_alloc(64, 65);
        CHECK(aa && (uintptr_t)aa % 64 == 0);
        free(aa);
        void *(*volatile alloc_aligned)(size_t, size_t) = aligned_alloc;
        CHECK(!alloc_aligned(24, 64) && errno == EINVAL);
        CHECK(!alloc_aligned(0, 64) && errno == EINVAL);
        /* Blocks above the cached sizes merge as soon as they are free. */
        void *first = malloc(400), *middle = malloc(400), *last = malloc(400);
        CHECK(first && middle && last);
        uintptr_t address = (uintptr_t)first;
        free(first);
        free(middle);
        void *merged = malloc(820);
        CHECK((uintptr_t)merged == address);
        free(last);
        free(merged);

        /* When 96- and 112-byte spans are both free, reserve the
           larger one for a request that cannot fit in the smaller. */
        void *a = malloc(64), *gap = malloc(1), *b = malloc(80), *end = malloc(1);
        CHECK(a && b && gap && end);
        uintptr_t small = (uintptr_t)a, large = (uintptr_t)b;
        free(a);
        free(b);
        a = malloc(64);
        b = malloc(80);
        CHECK((uintptr_t)a == small && (uintptr_t)b == large);
        free(gap);
        free(end);
        free(a);
        free(b);
        return 0;
    }
    if (argc > 1) {
        for (int i = 0; i < 10000; ++i) {
            size_t n = (size_t)(2047 + i % 3);
            unsigned char *p = malloc(n);
            CHECK(p);
            p[n - 1] = 42;
            free(p);
        }
        return 0;
    }
    free(NULL);
    void *zero = malloc(0);
    free(zero);
    void *p = malloc(73);
    CHECK(p);
    memset(p, 0xcc, 73);
    CHECK(!realloc(p, huge) && errno == ENOMEM && ((unsigned char *)p)[72] == 0xcc);
    errno = EDOM;
    free(p);
    CHECK(errno == EDOM);
    unsigned char *z = calloc(257, 31);
    CHECK(z);
    for (int i = 0; i < 257 * 31; ++i) CHECK(z[i] == 0);
    free(z);
    /* Keep the call observable under npkcee -O2. See research/calloc.c. */
    void *(*volatile allocate)(size_t, size_t) = calloc;
    CHECK(!allocate(huge / 2 + 1, 2) && errno == ENOMEM);
    p = aligned_alloc(4096, 8192);
    CHECK(p && (uintptr_t)p % 4096 == 0);
    free(p);
    p = (void *)1;
    errno = EDOM;
    CHECK(posix_memalign(&p, 24, 10) == EINVAL && p == (void *)1);
    CHECK(posix_memalign(&p, 64, 73) == 0 && (uintptr_t)p % 64 == 0);
    free(p);
    return trace();
}
