/* Package 805 paired benchmark: byte/string SIMD, fallback CPU, allocator and streams. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "timer.h"

#ifdef NPK_ALLOW_CAPS
extern volatile int __npk_cpu_caps;
#endif

static volatile uintptr_t sink;

static void report(const char *op, size_t n, size_t reps, unsigned long elapsed_ns) {
    printf("%s %zu %zu %lu\n", op, n, reps, elapsed_ns);
}

static void bench_bytes_strings(void) {
    static unsigned char a[65536 + 64], b[65536 + 64];
    memset(a, 'a', sizeof a);
    memset(b, 'a', sizeof b);

    /* memcpy */
    static const size_t cp_sz[] = { 8, 64, 256, 2048, 4096, 65536 };
    for (size_t i = 0; i < sizeof cp_sz / sizeof cp_sz[0]; ++i) {
        size_t n = cp_sz[i];
        size_t reps = (n <= 256) ? 200000 : (n <= 4096 ? 50000 : 4000);
        unsigned long t0 = now();
        for (size_t r = 0; r < reps; ++r) {
            a[0] = (unsigned char)r;
            sink ^= (uintptr_t)memcpy(b, a, n);
        }
        report("memcpy", n, reps, now() - t0);
    }

    /* memmove backward overlap (+7) */
    static const size_t mv_sz[] = { 64, 2048, 4096 };
    for (size_t i = 0; i < sizeof mv_sz / sizeof mv_sz[0]; ++i) {
        size_t n = mv_sz[i];
        size_t reps = (n <= 256) ? 200000 : 40000;
        unsigned long t0 = now();
        for (size_t r = 0; r < reps; ++r) {
            a[0] = (unsigned char)r;
            sink ^= (uintptr_t)memmove(a + 7, a, n);
        }
        report("memmove-bwd", n, reps, now() - t0);
    }

    /* memset */
    static const size_t set_sz[] = { 64, 2048, 65536 };
    for (size_t i = 0; i < sizeof set_sz / sizeof set_sz[0]; ++i) {
        size_t n = set_sz[i];
        size_t reps = (n <= 256) ? 200000 : (n <= 4096 ? 50000 : 4000);
        unsigned long t0 = now();
        for (size_t r = 0; r < reps; ++r)
            sink ^= (uintptr_t)memset(b, (int)(r & 255), n);
        report("memset", n, reps, now() - t0);
    }

    /* memcmp (equal up to last byte) */
    static const size_t cmp_sz[] = { 64, 2048, 65536 };
    for (size_t i = 0; i < sizeof cmp_sz / sizeof cmp_sz[0]; ++i) {
        size_t n = cmp_sz[i];
        memset(a, 'x', n);
        memset(b, 'x', n);
        size_t reps = (n <= 256) ? 200000 : (n <= 4096 ? 50000 : 4000);
        unsigned long t0 = now();
        for (size_t r = 0; r < reps; ++r) {
            b[n - 1] = (unsigned char)('x' + (r & 1));
            sink += (uintptr_t)memcmp(a, b, n);
        }
        report("memcmp", n, reps, now() - t0);
    }

    /* memchr / memrchr */
    static const size_t chr_sz[] = { 64, 2048, 65536 };
    for (size_t i = 0; i < sizeof chr_sz / sizeof chr_sz[0]; ++i) {
        size_t n = chr_sz[i];
        memset(a, 'm', n);
        a[n - 1] = '!';
        size_t reps = (n <= 256) ? 200000 : (n <= 4096 ? 50000 : 4000);
        unsigned long t0 = now();
        for (size_t r = 0; r < reps; ++r)
            sink ^= (uintptr_t)memchr(a, '!', n);
        report("memchr", n, reps, now() - t0);
        if (n <= 2048) {
            a[n - 1] = 'm';
            a[0] = '!';
            t0 = now();
            for (size_t r = 0; r < reps; ++r)
                sink ^= (uintptr_t)memrchr(a, '!', n);
            report("memrchr", n, reps, now() - t0);
        }
    }

    /* strlen */
    static const size_t sl_sz[] = { 8, 64, 256, 2048, 4096, 65536 };
    for (size_t i = 0; i < sizeof sl_sz / sizeof sl_sz[0]; ++i) {
        size_t n = sl_sz[i];
        memset(a, 's', n);
        a[n] = '\0';
        size_t reps = (n <= 256) ? 200000 : (n <= 4096 ? 50000 : 4000);
        unsigned long t0 = now();
        for (size_t r = 0; r < reps; ++r) {
            a[0] = (unsigned char)('a' + (r & 15));
            sink += strlen((const char *)a);
        }
        report("strlen", n, reps, now() - t0);
    }

    /* strcmp / strchr / strcpy */
    static const size_t st_sz[] = { 64, 2048, 8192 };
    for (size_t i = 0; i < sizeof st_sz / sizeof st_sz[0]; ++i) {
        size_t n = st_sz[i];
        memset(a, 'k', n); a[n] = '\0';
        memset(b, 'k', n); b[n] = '\0';
        size_t reps = (n <= 256) ? 200000 : (n <= 2048 ? 50000 : 15000);
        unsigned long t0 = now();
        for (size_t r = 0; r < reps; ++r) {
            b[n - 1] = (unsigned char)('k' + (r & 1));
            sink += (uintptr_t)strcmp((const char *)a, (const char *)b);
        }
        report("strcmp", n, reps, now() - t0);

        if (n <= 2048) {
            a[n - 1] = 'Z';
            t0 = now();
            for (size_t r = 0; r < reps; ++r)
                sink ^= (uintptr_t)strchr((const char *)a, 'Z');
            report("strchr", n, reps, now() - t0);

            t0 = now();
            for (size_t r = 0; r < reps; ++r) {
                a[0] = (unsigned char)('a' + (r & 15));
                sink ^= (uintptr_t)strcpy((char *)b, (const char *)a);
            }
            report("strcpy", n, reps, now() - t0);
            a[n - 1] = 'k';
        }
    }
}

static void bench_alloc_single(void) {
    /* Single-threaded malloc+free */
    static const size_t szs[] = { 8, 64, 256, 2048, 4096, 65536 };
    for (size_t i = 0; i < sizeof szs / sizeof szs[0]; ++i) {
        size_t n = szs[i];
        size_t reps = (n == 65536) ? 50000 : 200000;
        unsigned long t0 = now();
        for (size_t r = 0; r < reps; ++r) {
            char *p = malloc(n);
            p[0] = (char)r;
            sink ^= (uintptr_t)p;
            free(p);
        }
        report("alloc-st", n, reps, now() - t0);
    }

    /* Mixed 96-slot trace (1..4096 B) */
    {
        void *slots[96] = { 0 };
        unsigned rng = 0x13579bdfu;
        size_t reps = 200000;
        unsigned long t0 = now();
        for (size_t r = 0; r < reps; ++r) {
            rng = rng * 1664525u + 1013904223u;
            size_t idx = (rng >> 24) % 96u;
            if (slots[idx]) { free(slots[idx]); slots[idx] = NULL; }
            else {
                size_t want = ((rng >> 8) & 4095u) + 1u;
                char *p = malloc(want);
                p[0] = (char)r;
                slots[idx] = p;
                sink ^= (uintptr_t)p;
            }
        }
        report("alloc-mixed", 0, reps, now() - t0);
        for (int i = 0; i < 96; ++i) free(slots[i]);
    }

    /* In-place realloc growth into free right neighbor */
    {
        size_t reps = 100000;
        unsigned long t0 = now();
        for (size_t r = 0; r < reps; ++r) {
            char *a = malloc(64);
            char *b = malloc(256);
            char *c = malloc(64);
            a[0] = (char)r;
            free(b);
            a = realloc(a, 240);
            sink ^= (uintptr_t)a;
            free(a);
            free(c);
        }
        report("realloc-grow", 240, reps, now() - t0);
    }
}

typedef struct {
    size_t size;
    size_t reps;
    unsigned long elapsed;
} MtArg;

static void *mt_worker(void *arg) {
    MtArg *m = (MtArg *)arg;
    unsigned long t0 = now();
    for (size_t r = 0; r < m->reps; ++r) {
        char *p = malloc(m->size);
        p[0] = (char)r;
        sink ^= (uintptr_t)p;
        free(p);
    }
    m->elapsed = now() - t0;
    return NULL;
}

static void bench_streams_single(void) {
    /* fputc / fgetc / putc_unlocked / fread(64) / fwrite(64) / getline(64,2048) / snprintf(2048) */
    FILE *f = tmpfile();
    if (!f) _exit(2);
    size_t reps = 200000;
    unsigned long t0 = now();
    for (size_t r = 0; r < reps; ++r) {
        if ((r & 4095) == 0) rewind(f);
        sink += (uintptr_t)fputc('a', f);
    }
    report("fputc-st", 1, reps, now() - t0);

    t0 = now();
    for (size_t r = 0; r < reps; ++r) {
        if ((r & 4095) == 0) rewind(f);
        sink += (uintptr_t)putc_unlocked('a', f);
    }
    report("putc_unlocked", 1, reps, now() - t0);

    rewind(f);
    char rec[2048], dst[2048];
    memset(rec, 'x', sizeof rec);
    rec[63] = '\n';
    size_t nrec = 4096;
    for (size_t i = 0; i < nrec; ++i) fwrite(rec, 1, 64, f);
    fflush(f);
    rewind(f);
    t0 = now();
    for (size_t i = 0; i < nrec; ++i) sink += fread(dst, 1, 64, f);
    report("fread-st", 64, nrec, now() - t0);

    rewind(f);
    t0 = now();
    for (size_t i = 0; i < nrec; ++i) sink += fwrite(rec, 1, 64, f);
    fflush(f);
    report("fwrite-st", 64, nrec, now() - t0);

    rewind(f);
    char *line = NULL;
    size_t cap = 0;
    t0 = now();
    for (size_t i = 0; i < nrec; ++i) sink += (uintptr_t)getline(&line, &cap, f);
    report("getline-st", 64, nrec, now() - t0);
    free(line);
    fclose(f);

    static char text[2049], out[2100];
    memset(text, 's', 2048);
    text[2048] = '\0';
    size_t freps = 50000;
    t0 = now();
    for (size_t r = 0; r < freps; ++r) {
        text[0] = (char)('a' + (r & 15));
        sink += (uintptr_t)snprintf(out, sizeof out, "%d:%08x:%s", -123456, 0xcafeu, text);
    }
    report("snprintf", 2048, freps, now() - t0);
}

static void bench_alloc_mt(void) {
    /* 4 threads concurrent alloc+free */
    static const size_t szs[] = { 64, 2049 };
    for (size_t si = 0; si < 2; ++si) {
        pthread_t th[4];
        MtArg args[4];
        for (int i = 0; i < 4; ++i) {
            args[i].size = szs[si];
            args[i].reps = 100000;
            args[i].elapsed = 0;
            pthread_create(&th[i], NULL, mt_worker, &args[i]);
        }
        unsigned long total = 0;
        for (int i = 0; i < 4; ++i) {
            pthread_join(th[i], NULL);
            total += args[i].elapsed;
        }
        report("alloc-mt4", szs[si], 400000, total);
    }
}

int main(int argc, char **argv) {
    int sse2_only = (argc > 1 && strcmp(argv[1], "--sse2") == 0);
#ifdef NPK_ALLOW_CAPS
    __npk_cpu_caps = sse2_only ? 1 : 0;
#else
    (void)sse2_only;
#endif
    bench_bytes_strings();
    if (!sse2_only) {
        bench_alloc_single();
        bench_streams_single();
        bench_alloc_mt();
    }
    return 0;
}
