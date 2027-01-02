/* Sorting against a model, and searches whose reads must stay inside a page. */
#include <stdint.h>
#include <sys/mman.h>
#include <wchar.h>
#include "check.h"

static unsigned seed = 12345;
static int any(void) {
    seed = seed * 1103515245u + 12345u;
    return (int)(seed >> 8 & 0x7fffff);
}
static size_t width;
static long compared;
static unsigned char *low, *high;
static int key(const void *p) {
    const unsigned char *c = p;
    CHECK(c >= low && c + width <= high && !((size_t)(c - low) % width));
    return width >= 4 ? c[0] | c[1] << 8 | c[2] << 16 : width >= 2 ? c[0] | c[1] << 8 : c[0];
}
static int by_key(const void *a, const void *b) {
    compared++;
    int x = key(a), y = key(b);
    return (x > y) - (x < y);
}
/* Comparators that contradict themselves may not lead out of the array. */
static int random_order(const void *a, const void *b) {
    key(a), key(b);
    CHECK(++compared < 50000000);
    return any() % 3 - 1;
}
static int always_more(const void *a, const void *b) {
    key(a), key(b);
    compared++;
    return 1;
}
static int counted(const void *a, const void *b, void *n) {
    ++*(long *)n;
    return by_key(a, b);
}
static uint64_t content(const unsigned char *p, int n) {
    uint64_t sum = 0;
    for (int i = 0; i < n; i++) {
        uint64_t h = 5381;
        for (size_t k = 0; k < width; k++) h = h * 33 + p[i * width + k];
        sum += h * h;
    }
    return sum;
}

static void sorting(void) {
    static const size_t widths[] = {1, 2, 3, 4, 5, 8, 12, 16, 17, 31, 40, 257};
    static unsigned char b[1400 * 257 + 64];
    for (size_t w = 0; w < sizeof widths / sizeof *widths; w++)
        for (int shape = 0; shape < 8; shape++)
            for (int n = 0; n < 1400; n = n < 20 ? n + 1 : n * 2 + any() % 5) {
                width = widths[w];
                low = b + 32;
                high = low + n * width;
                memset(b, 0xee, sizeof b);
                for (int i = 0; i < n; i++) {
                    int v = shape == 0 ? any() : shape == 1 ? i : shape == 2 ? n - i : shape == 3 ? any() % 4
                          : shape == 4 ? 7 : shape == 5 ? (i < n / 2 ? i : n - i) : shape == 6 ? (i % 2 ? i : n - i)
                          : i + (any() % 50 ? 0 : any() % n);
                    for (size_t k = 0; k < width; k++) low[i * width + k] = k < 4 ? v >> 8 * (k % 3) : any();
                }
                uint64_t before = content(low, n);
                long count = 0;
                compared = 0;
                if (shape & 1) qsort_r(low, n, width, counted, &count);
                else qsort(low, n, width, by_key);
                CHECK(!(shape & 1) || count == compared);
                for (int i = 1; i < n; i++) CHECK(key(low + (i - 1) * width) <= key(low + i * width));
                CHECK(before == content(low, n));
                for (int i = 0; i < 32; i++) CHECK(b[i] == 0xee && high[i] == 0xee);
#ifdef CHECK_NPK
                if (n < 300) {
                    compared = 0;
                    qsort(low, n, width, random_order);
                    qsort(low, n, width, always_more);
                }
#endif
            }
    (void)random_order, (void)always_more;
    /* Median-of-three killer: still n log n. */
    enum { N = 30000 };
    static int a[N];
    for (int i = 1, k = N / 2; i <= k; i++) {
        if (i & 1) a[i - 1] = i, a[i] = k + i;
        a[k + i - 1] = 2 * i;
    }
    width = 4, low = (void *)a, high = (void *)(a + N), compared = 0;
    qsort(a, N, 4, by_key);
    for (int i = 1; i < N; i++) CHECK(a[i - 1] <= a[i]);
    CHECK(compared < 15L * N * 6);
}

static void edges(void) {
    unsigned char *m = mmap(0, 12288, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(m != MAP_FAILED && !mprotect(m + 8192, 4096, PROT_NONE));
    unsigned char *end = m + 8192;
    for (int t = 0; t < 30000; t++) {
        /* strncmp may look at no byte past its limit or the terminator. */
        int n = any() % 70, at = any() % (n + 1), off = any() % 64;
        unsigned char *a = end - n, *b = m + off;
        for (int i = 0; i < n; i++) a[i] = b[i] = 1 + any() % 3;
        for (int i = n; i < n + 40; i++) b[i] = any();
        if (at < n) b[at] = any() % 4;
        int want = 0;
        for (int i = 0; i < n; i++) {
            if (a[i] != b[i]) { want = a[i] < b[i] ? -1 : 1; break; }
            if (!a[i]) break;
        }
        int got = strncmp((char *)a, (char *)b, n), other = strncmp((char *)b, (char *)a, n);
        CHECK((got > 0) - (got < 0) == want && (other > 0) - (other < 0) == -want);

        /* Spans. */
        char group[8];
        int g = any() % 7;
        for (int i = 0; i < g; i++) group[i] = "ab\x80\xff%z"[any() % 6];
        group[g] = 0;
        n = any() % 200;
        char *s = (char *)end - n - 1;
        for (int i = 0; i < n; i++) s[i] = "ab\x80\xff%zqr"[any() % (t & 1 ? 8 : 6)];
        s[n] = 0;
        size_t in = 0, out = 0;
        while (s[in] && strchr(group, s[in])) in++;
        while (s[out] && !strchr(group, s[out])) out++;
        CHECK(strspn(s, group) == in && strcspn(s, group) == out);
        CHECK(strpbrk(s, group) == (s[out] ? s + out : 0));

        /* Wide scans. */
        static const int32_t special[] = {0, 1, -1, 0x10000, INT32_MAX, INT32_MIN};
        n = any() % (t % 50 ? 60 : 1500);
        wchar_t *w = (wchar_t *)end - n, c = special[any() % 6];
        for (int i = 0; i < n; i++) w[i] = any() % 40 ? 0x100 + any() % 5 : c;
        int i = 0;
        while (i < n && w[i] != c) i++;
        CHECK(wmemchr(w, c, n) == (i < n ? w + i : 0));
        for (i = 0; i < n && w[i];) i++;
        CHECK(wcsnlen(w, n) == (size_t)i);
        if (n) {
            w[n - 1] = 0;
            for (i = 0; w[i];) i++;
            CHECK(wcslen(w) == (size_t)i);
        }
    }
    CHECK(!munmap(m, 12288));
    char buf[32] = "ab", *d = strndup("abcdef", 4);
    CHECK(!strcmp(strncat(buf, "cdef", 2), "abcd") && !strcmp(strcat(buf, ""), "abcd") && !strcmp(d, "abcd"));
    free(d);
}

int main(void) {
    sorting();
    edges();
    FINISH("order");
}
