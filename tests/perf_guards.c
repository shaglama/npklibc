/* Package 805 guard-page, fallback-CPU, allocator tcache and stream-lock checks. */
#define _GNU_SOURCE
#include <errno.h>
#include <locale.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef CHECK_NPK
extern volatile int __npk_cpu_caps;
#endif

static void die(const char *msg, size_t a, size_t b) {
    fprintf(stderr, "perf_guards FAIL: %s (a=%zu b=%zu)\n", msg, a, b);
    _exit(1);
}

#define CHECK(cond, msg, a, b) do { if (!(cond)) die((msg), (size_t)(a), (size_t)(b)); } while (0)

typedef struct {
    unsigned char *base;
    unsigned char *data;
    size_t data_len;
    size_t map_len;
} GuardBuf;

static GuardBuf make_guard_buf(size_t data_pages) {
    size_t page = 4096;
    size_t total = (data_pages + 2) * page;
    unsigned char *p = mmap(NULL, total, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(p != MAP_FAILED, "mmap guard", total, 0);
    CHECK(mprotect(p, page, PROT_NONE) == 0, "mprotect lo", 0, 0);
    CHECK(mprotect(p + (data_pages + 1) * page, page, PROT_NONE) == 0, "mprotect hi", 0, 0);
    GuardBuf g = { p, p + page, data_pages * page, total };
    return g;
}

static void free_guard_buf(GuardBuf g) {
    CHECK(munmap(g.base, g.map_len) == 0, "munmap guard", g.map_len, 0);
}

static unsigned char pat(size_t i, unsigned seed) {
    unsigned v = (unsigned)((i * 131u + seed * 37u + 17u) & 255u);
    return (unsigned char)(v == 0 ? 1u : v);
}

static void test_bytes_and_strings(GuardBuf ga, GuardBuf gb, unsigned mode_tag) {
    static const size_t sizes[] = {
        0, 1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 17, 23, 31, 32, 33,
        47, 48, 63, 64, 65, 95, 96, 127, 128, 129, 191, 255, 256, 257,
        511, 513, 1024, 2047, 2048, 2049, 4095, 4096, 4100
    };
    const size_t nsizes = sizeof sizes / sizeof sizes[0];
    unsigned char *a_end = ga.data + ga.data_len;
    unsigned char *b_end = gb.data + gb.data_len;

    /* 1. memcpy, mempcpy, memset, memset_explicit, memcmp against BOTH guard pages. */
    for (size_t si = 0; si < nsizes; ++si) {
        size_t n = sizes[si];
        for (int place = 0; place < 2; ++place) {
            size_t max_off = (place == 0) ? 64 : 1;
            for (size_t off = 0; off < max_off; off += (n > 256 ? 17 : 7)) {
                unsigned char *src = (place == 0) ? (ga.data + off) : (a_end - n);
                unsigned char *dst = (place == 0) ? (gb.data + ((off + 5) & 63)) : (b_end - n);
                for (size_t i = 0; i < n; ++i) src[i] = pat(i, (unsigned)(si + off + mode_tag));

                void *rm = memcpy(dst, src, n);
                CHECK(rm == dst, "memcpy ret", n, off);
                CHECK(memcmp(dst, src, n) == 0, "memcpy/memcmp eq", n, off);

                /* mempcpy */
                void *rs = memset(dst, (int)(0x100 + ((si + 3) & 0x7f)), n);
                CHECK(rs == dst, "memset ret", n, off);
                unsigned char fill = (unsigned char)((si + 3) & 0x7f);
                for (size_t i = 0; i < n; ++i)
                    CHECK(dst[i] == fill, "memset val", n, i);

                void *rp = mempcpy(dst, src, n);
                CHECK(rp == dst + n, "mempcpy ret", n, off);
                CHECK(memcmp(dst, src, n) == 0, "mempcpy cmp", n, off);

                /* memcmp diffs at start, middle, end and unsigned-byte order */
                if (n > 0) {
                    size_t spots[3] = { 0, n / 2, n - 1 };
                    for (int k = 0; k < 3; ++k) {
                        size_t pos = spots[k];
                        unsigned char old = dst[pos];
                        dst[pos] = 0x01;
                        src[pos] = 0xff;
                        CHECK(memcmp(dst, src, n) < 0, "memcmp <0 unsigned", n, pos);
                        CHECK(memcmp(src, dst, n) > 0, "memcmp >0 unsigned", n, pos);
                        dst[pos] = old;
                        src[pos] = old;
                    }
                }

                /* memset_explicit */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L
                void *re = memset_explicit(dst, 0x25a, n);
                CHECK(re == dst, "memset_explicit ret", n, off);
                for (size_t i = 0; i < n; ++i)
                    CHECK(dst[i] == 0x5a, "memset_explicit val", n, i);
#endif
            }
        }
    }

    /* 2. memmove overlaps in both directions right against leading and trailing guards. */
    static const size_t shifts[] = { 0, 1, 2, 7, 15, 16, 31, 32, 33, 63, 64, 127, 128, 200 };
    static const size_t mv_sizes[] = { 0, 1, 2, 3, 7, 8, 16, 31, 32, 33, 63, 64, 65, 127, 128, 129, 255, 513, 2049, 4096 };
    unsigned char ref[4096];
    for (size_t si = 0; si < sizeof mv_sizes / sizeof mv_sizes[0]; ++si) {
        size_t n = mv_sizes[si];
        for (size_t sh = 0; sh < sizeof shifts / sizeof shifts[0]; ++sh) {
            size_t d = shifts[sh];
            if (n + d > ga.data_len) continue;
            for (size_t i = 0; i < n; ++i) ref[i] = pat(i, (unsigned)(si * 19 + sh + mode_tag));

            /* Backward overlap (dst > src) flush against trailing guard page */
            unsigned char *base_hi = a_end - (n + d);
            memcpy(base_hi, ref, n);
            CHECK(memmove(base_hi + d, base_hi, n) == base_hi + d, "memmove bwd ret", n, d);
            CHECK(memcmp(base_hi + d, ref, n) == 0, "memmove bwd data", n, d);

            /* Forward overlap (dst < src) flush against leading guard page */
            unsigned char *base_lo = ga.data;
            memcpy(base_lo + d, ref, n);
            CHECK(memmove(base_lo, base_lo + d, n) == base_lo, "memmove fwd ret", n, d);
            CHECK(memcmp(base_lo, ref, n) == 0, "memmove fwd data", n, d);
        }
    }

    /* 3. memchr / memrchr / memccpy strictly bounded against guard pages. */
    for (size_t si = 0; si < nsizes; ++si) {
        size_t n = sizes[si];
        unsigned char *hi = a_end - n;
        memset(hi, 'A', n);
        CHECK(memchr(hi, 'Z', n) == NULL, "memchr absent hi", n, mode_tag);
        CHECK(memrchr(hi, 'Z', n) == NULL, "memrchr absent hi", n, mode_tag);
        if (n > 0) {
            /* Match right at trailing guard edge with huge n (must not read next page!). */
            hi[n - 1] = 'Z';
            CHECK(memchr(hi, 'Z', (size_t)-1) == hi + n - 1, "memchr huge-n hi", n, mode_tag);
            CHECK(memchr(hi, 'Z' | 0x300, 100000) == hi + n - 1, "memchr mask-c hi", n, mode_tag);
            CHECK(memrchr(hi, 'Z', n) == hi + n - 1, "memrchr end hi", n, mode_tag);

            /* Match at index 0 with leading guard right before it. */
            unsigned char *lo = ga.data;
            memset(lo, 'A', n);
            lo[0] = 'Q';
            CHECK(memchr(lo, 'Q', (size_t)-1) == lo, "memchr start lo", n, mode_tag);
            CHECK(memrchr(lo, 'Q', n) == lo, "memrchr start lo", n, mode_tag);

            /* memccpy stopping right before trailing guard with huge n */
            unsigned char *dst = b_end - n;
            memset(dst, 'X', n);
            void *cc = memccpy(dst, hi, 'Z', 100000);
            CHECK(cc == dst + n, "memccpy hit ret", n, mode_tag);
            CHECK(memcmp(dst, hi, n) == 0, "memccpy hit data", n, mode_tag);

            /* memccpy miss with exact n right up to guard */
            hi[n - 1] = 'A';
            CHECK(memccpy(dst, hi, 'Z', n) == NULL, "memccpy miss ret", n, mode_tag);
            CHECK(memcmp(dst, hi, n) == 0, "memccpy miss data", n, mode_tag);
        }
    }
    /* Fine sweep of alignments 0..63 right before trailing guard page for memchr */
    for (size_t len = 1; len <= 192; ++len) {
        unsigned char *p = a_end - len;
        memset(p, 'm', len);
        p[len - 1] = '!';
        CHECK(memchr(p, '!', (size_t)-1) == p + len - 1, "memchr sweep hi", len, mode_tag);
        CHECK(memrchr(p, '!', len) == p + len - 1, "memrchr sweep hi", len, mode_tag);
        p[0] = '!';
        CHECK(memchr(p, '!', (size_t)-1) == p, "memchr sweep first", len, mode_tag);
        CHECK(memrchr(p, '!', len) == p + len - 1, "memrchr sweep last", len, mode_tag);
    }

    /* 4. strlen, strnlen, strchr, strchrnul, strrchr right against guard pages. */
    for (size_t si = 0; si < nsizes; ++si) {
        size_t n = sizes[si];
        if (n + 1 > ga.data_len) continue;
        unsigned char *hi = a_end - (n + 1);
        memset(hi, 'b', n);
        hi[n] = '\0';
        CHECK(strlen((const char *)hi) == n, "strlen hi", n, mode_tag);
        CHECK(strnlen((const char *)hi, (size_t)-1) == n, "strnlen huge hi", n, mode_tag);
        CHECK(strnlen((const char *)hi, n) == n, "strnlen exact hi", n, mode_tag);
        if (n > 0) CHECK(strnlen((const char *)hi, n - 1) == n - 1, "strnlen short hi", n, mode_tag);
        CHECK(strchr((const char *)hi, 'z') == NULL, "strchr miss hi", n, mode_tag);
        CHECK(strchr((const char *)hi, '\0') == (char *)(hi + n), "strchr nul hi", n, mode_tag);
        CHECK(strchrnul((const char *)hi, 'z') == (char *)(hi + n), "strchrnul miss hi", n, mode_tag);
        CHECK(strrchr((const char *)hi, 'z') == NULL, "strrchr miss hi", n, mode_tag);
        CHECK(strrchr((const char *)hi, '\0') == (char *)(hi + n), "strrchr nul hi", n, mode_tag);
        if (n > 0) {
            hi[0] = 'k';
            hi[n - 1] = 'k';
            CHECK(strchr((const char *)hi, 'k') == (char *)hi, "strchr first hi", n, mode_tag);
            CHECK(strchrnul((const char *)hi, 'k') == (char *)hi, "strchrnul first hi", n, mode_tag);
            CHECK(strrchr((const char *)hi, 'k') == (char *)(hi + n - 1), "strrchr last hi", n, mode_tag);
            hi[n - 1] = 'b';
            if (n > 1) CHECK(strrchr((const char *)hi, 'k') == (char *)hi, "strrchr only-first hi", n, mode_tag);
            else CHECK(strrchr((const char *)hi, 'k') == NULL, "strrchr cleared hi", n, mode_tag);
        }
        /* Unterminated buffer right up to guard page for strnlen */
        unsigned char *ut = a_end - n;
        memset(ut, 'c', n);
        CHECK(strnlen((const char *)ut, n) == n, "strnlen unterminated hi", n, mode_tag);
    }
    /* Fine sweep 0..192 right against trailing guard page */
    for (size_t len = 0; len <= 192; ++len) {
        unsigned char *p = a_end - (len + 1);
        memset(p, 'x', len);
        p[len] = '\0';
        CHECK(strlen((const char *)p) == len, "strlen fine", len, mode_tag);
        CHECK(strnlen((const char *)p, (size_t)-1) == len, "strnlen fine", len, mode_tag);
        CHECK(strchr((const char *)p, 'y') == NULL, "strchr fine miss", len, mode_tag);
        CHECK(strchrnul((const char *)p, 'y') == (char *)(p + len), "strchrnul fine", len, mode_tag);
        CHECK(strrchr((const char *)p, 'y') == NULL, "strrchr fine miss", len, mode_tag);
        if (len > 0) {
            p[len / 2] = 'y';
            CHECK(strchr((const char *)p, 'y') == (char *)(p + len / 2), "strchr fine mid", len, mode_tag);
            CHECK(strrchr((const char *)p, 'y') == (char *)(p + len / 2), "strrchr fine mid", len, mode_tag);
        }
    }

    /* 5. strcmp / strncmp / strcoll / strcoll_l across mismatched page-end offsets! */
    locale_t loc = newlocale(LC_ALL_MASK, "C", (locale_t)0);
    CHECK(loc != (locale_t)0, "newlocale C", 0, 0);
    for (size_t len = 0; len <= 170; ++len) {
        for (size_t skew = 0; skew <= 35; skew += 7) {
            unsigned char *sa = a_end - (len + 1);
            unsigned char *sb = b_end - (len + 1 + skew);
            memset(sa, 'p', len); sa[len] = '\0';
            memset(sb, 'p', len); sb[len] = '\0';
            CHECK(strcmp((const char *)sa, (const char *)sb) == 0, "strcmp eq skew", len, skew);
            CHECK(strncmp((const char *)sa, (const char *)sb, len + 50) == 0, "strncmp eq skew", len, skew);
            CHECK(strcoll((const char *)sa, (const char *)sb) == 0, "strcoll eq skew", len, skew);
            CHECK(strcoll_l((const char *)sa, (const char *)sb, loc) == 0, "strcoll_l eq skew", len, skew);
            if (len > 0) {
                sa[len - 1] = 0x01;
                sb[len - 1] = 0xff;
                CHECK(strcmp((const char *)sa, (const char *)sb) < 0, "strcmp <0 hi", len, skew);
                CHECK(strcmp((const char *)sb, (const char *)sa) > 0, "strcmp >0 hi", len, skew);
                CHECK(strncmp((const char *)sa, (const char *)sb, len) < 0, "strncmp <0 hi", len, skew);
                CHECK(strncmp((const char *)sa, (const char *)sb, len - 1) == 0, "strncmp prefix eq", len, skew);
                CHECK(strcoll_l((const char *)sa, (const char *)sb, loc) < 0, "strcoll_l <0 hi", len, skew);
            }
            /* Unterminated strncmp right up to BOTH guard pages */
            unsigned char *ua = a_end - len;
            unsigned char *ub = b_end - len;
            memset(ua, 'q', len);
            memset(ub, 'q', len);
            CHECK(strncmp((const char *)ua, (const char *)ub, len) == 0, "strncmp unterm hi", len, skew);
        }
    }

    /* 6. strcpy / stpcpy / strncpy / stpncpy / strxfrm / strxfrm_l against guards. */
    for (size_t si = 0; si < nsizes; ++si) {
        size_t n = sizes[si];
        if (n + 1 > ga.data_len) continue;
        unsigned char *src = a_end - (n + 1);
        unsigned char *dst = b_end - (n + 1);
        for (size_t i = 0; i < n; ++i) src[i] = pat(i, (unsigned)(si + 7 + mode_tag));
        src[n] = '\0';

        memset(dst, 0xee, n + 1);
        CHECK(strcpy((char *)dst, (const char *)src) == (char *)dst, "strcpy ret", n, mode_tag);
        CHECK(memcmp(dst, src, n + 1) == 0, "strcpy data", n, mode_tag);

        memset(dst, 0xee, n + 1);
        CHECK(stpcpy((char *)dst, (const char *)src) == (char *)(dst + n), "stpcpy ret", n, mode_tag);
        CHECK(memcmp(dst, src, n + 1) == 0, "stpcpy data", n, mode_tag);

        CHECK(strxfrm(NULL, (const char *)src, 0) == n, "strxfrm null0", n, mode_tag);
        CHECK(strxfrm_l(NULL, (const char *)src, 0, loc) == n, "strxfrm_l null0", n, mode_tag);
        memset(dst, 0xee, n + 1);
        CHECK(strxfrm((char *)dst, (const char *)src, n + 1) == n, "strxfrm ret", n, mode_tag);
        CHECK(memcmp(dst, src, n + 1) == 0, "strxfrm data", n, mode_tag);
        memset(dst, 0xee, n + 1);
        CHECK(strxfrm_l((char *)dst, (const char *)src, n + 1, loc) == n, "strxfrm_l ret", n, mode_tag);
        CHECK(memcmp(dst, src, n + 1) == 0, "strxfrm_l data", n, mode_tag);

        size_t pad = (n + 37 <= gb.data_len) ? n + 37 : n + 1;
        unsigned char *pdst = b_end - pad;
        memset(pdst, 0xaa, pad);
        CHECK(stpncpy((char *)pdst, (const char *)src, pad) == (char *)(pdst + n), "stpncpy ret", n, pad);
        CHECK(memcmp(pdst, src, n) == 0, "stpncpy prefix", n, pad);
        for (size_t i = n; i < pad; ++i) CHECK(pdst[i] == 0, "stpncpy zero pad", n, i);

        memset(pdst, 0xaa, pad);
        CHECK(strncpy((char *)pdst, (const char *)src, pad) == (char *)pdst, "strncpy ret", n, pad);
        CHECK(memcmp(pdst, src, n) == 0, "strncpy prefix", n, pad);
        for (size_t i = n; i < pad; ++i) CHECK(pdst[i] == 0, "strncpy zero pad", n, i);
    }
    freelocale(loc);

    /* 7. snprintf %s right up against trailing guard page (exercises strlen_addr). */
    char outbuf[4200];
    static const size_t fmt_sizes[] = { 0, 1, 7, 16, 31, 32, 33, 64, 2047, 2048, 2049, 4095, 4096 };
    for (size_t si = 0; si < sizeof fmt_sizes / sizeof fmt_sizes[0]; ++si) {
        size_t n = fmt_sizes[si];
        unsigned char *s = a_end - (n + 1);
        memset(s, 's', n);
        s[n] = '\0';
        int rc = snprintf(outbuf, sizeof outbuf, "P:%s:S", (const char *)s);
        CHECK(rc == (int)(n + 4), "snprintf guard rc", n, (size_t)rc);
        CHECK(outbuf[0] == 'P' && outbuf[1] == ':' && outbuf[n + 2] == ':' && outbuf[n + 3] == 'S' && outbuf[n + 4] == '\0',
              "snprintf guard body", n, mode_tag);
    }
}

/* ---------- Single-threaded -> multi-threaded flockfile handoff ---------- */

typedef struct {
    FILE *fp;
    volatile int tried;
    volatile int acquired;
} LockHandoff;

static void *lock_worker(void *arg) {
    LockHandoff *h = (LockHandoff *)arg;
    /* Main thread locked fp while single-threaded; trylock MUST fail now! */
    int tr = ftrylockfile(h->fp);
    CHECK(tr != 0, "ftrylockfile must fail while held by main", (size_t)tr, 0);
    __atomic_store_n(&h->tried, 1, __ATOMIC_RELEASE);
    flockfile(h->fp);
    __atomic_store_n(&h->acquired, 1, __ATOMIC_RELEASE);
    funlockfile(h->fp);
    return NULL;
}

/* ---------- Multi-threaded tcache stress ---------- */

static void *tcache_worker(void *arg) {
    unsigned id = (unsigned)(uintptr_t)arg;
    static const size_t szs[] = { 0, 1, 16, 24, 32, 48, 64, 96, 128, 256, 300, 512, 1024, 2048, 2049, 4096, 8192, 9000 };
    const size_t nsz = sizeof szs / sizeof szs[0];
    void *ptrs[32];
    size_t lens[32];
    memset(ptrs, 0, sizeof ptrs);
    memset(lens, 0, sizeof lens);
    unsigned rng = 0x1234567u ^ (id * 2654435761u);
    for (int iter = 0; iter < 1500; ++iter) {
        rng = rng * 1664525u + 1013904223u;
        size_t slot = (rng >> 16) & 31u;
        size_t want = szs[(rng >> 8) % nsz];
        if (ptrs[slot]) {
            unsigned char expect = (unsigned char)((id * 13u + slot) & 255u);
            unsigned char *p = (unsigned char *)ptrs[slot];
            if (lens[slot] > 0) {
                CHECK(p[0] == expect && p[lens[slot] - 1] == expect, "mt alloc corrupt", id, slot);
            }
            if ((iter & 7) == 0 && lens[slot] > 0 && lens[slot] <= 4096) {
                size_t next = lens[slot] + 128;
                unsigned char *q = realloc(p, next);
                CHECK(q != NULL, "mt realloc", id, next);
                CHECK(q[0] == expect && q[lens[slot] - 1] == expect, "mt realloc preserve", id, next);
                memset(q + lens[slot], expect, next - lens[slot]);
                ptrs[slot] = q;
                lens[slot] = next;
                continue;
            }
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L
            if ((iter & 3) == 1) free_sized(p, lens[slot]);
            else free(p);
#else
            free(p);
#endif
            ptrs[slot] = NULL;
            lens[slot] = 0;
        } else {
            unsigned char *p = ((iter & 5) == 0) ? calloc(1, want) : malloc(want);
            CHECK(p != NULL, "mt alloc", id, want);
            if ((iter & 5) == 0 && want > 0) {
                CHECK(p[0] == 0 && p[want - 1] == 0, "mt calloc zero", id, want);
            }
            unsigned char mark = (unsigned char)((id * 13u + slot) & 255u);
            if (want > 0) { p[0] = mark; p[want - 1] = mark; }
            ptrs[slot] = p;
            lens[slot] = want;
        }
    }
    for (int i = 0; i < 32; ++i) free(ptrs[i]);
    return NULL;
}

static void *short_lived_worker(void *arg) {
    (void)arg;
    void *a[48];
    for (int i = 0; i < 48; ++i) a[i] = malloc((size_t)(16 + (i % 16) * 16));
    for (int i = 0; i < 48; ++i) free(a[i]);
    return NULL;
}

#ifdef CHECK_NPK
static void expect_trap(void (*fn)(void), const char *label) {
    pid_t pid = fork();
    CHECK(pid >= 0, "fork trap", 0, 0);
    if (pid == 0) {
        fn();
        _exit(0);
    }
    int st = 0;
    CHECK(waitpid(pid, &st, 0) == pid, "waitpid trap", 0, 0);
    CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 125, label, (size_t)st, 125);
}

static void trap_mt_double_free(void) {
    void *(*volatile mfn)(size_t) = malloc;
    void (*volatile ffn)(void *) = free;
    void *p = mfn(64);
    ffn(p);
    ffn(p);
}

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L
static void trap_mt_free_sized(void) {
    void *(*volatile mfn)(size_t) = malloc;
    void (*volatile fsfn)(void *, size_t) = free_sized;
    void *p = mfn(64);
    fsfn(p, 65);
}

static void trap_mt_free_aligned_sized(void) {
    void *(*volatile afn)(size_t, size_t) = aligned_alloc;
    void (*volatile fafn)(void *, size_t, size_t) = free_aligned_sized;
    void *p = afn(64, 128);
    fafn(p, 64, 127);
}
#endif
#endif

int main(void) {
    GuardBuf ga = make_guard_buf(2);
    GuardBuf gb = make_guard_buf(2);

    /* Pass 0: native CPU path */
#ifdef CHECK_NPK
    __npk_cpu_caps = 0;
    CHECK(strlen("probe") == 5, "probe strlen", 0, 0);
    int native_caps = __npk_cpu_caps;
    CHECK((native_caps & 1) != 0, "cpu caps probed", (size_t)native_caps, 0);
#endif
    test_bytes_and_strings(ga, gb, 0);

#ifdef CHECK_NPK
    /* Pass 1: forced baseline SSE2 fallback CPU */
    __npk_cpu_caps = 1;
    test_bytes_and_strings(ga, gb, 1);
    CHECK(__npk_cpu_caps == 1, "fallback caps kept", (size_t)__npk_cpu_caps, 1);

    /* Pass 2: re-probe restores native capabilities */
    __npk_cpu_caps = 0;
    CHECK(memchr("reprobe", 'p', 7) != NULL, "reprobe memchr", 0, 0);
    CHECK(__npk_cpu_caps == native_caps, "reprobe caps match", (size_t)__npk_cpu_caps, (size_t)native_caps);
#endif
    free_guard_buf(ga);
    free_guard_buf(gb);

    /* Single-threaded coalescing above the cached sizes, and in-place realloc,
       BEFORE any thread starts */
    {
        unsigned char *a = malloc(300);
        unsigned char *b = malloc(500);
        unsigned char *c = malloc(300);
        CHECK(a && b && c, "st allocs", 0, 0);
        for (size_t i = 0; i < 48; ++i) a[i] = (unsigned char)(i + 1);
        free(b);
        unsigned char *grown = realloc(a, 700);
#ifdef CHECK_NPK
        CHECK(grown == a, "st in-place realloc right-merge", (uintptr_t)grown, (uintptr_t)a);
#else
        CHECK(grown != NULL, "st realloc grow", 0, 0);
#endif
        for (size_t i = 0; i < 48; ++i) CHECK(grown[i] == (unsigned char)(i + 1), "st realloc data", i, 0);
        free(grown);
        free(c);

        /* Single-threaded immediate coalescing check */
        void *f1 = malloc(400), *f2 = malloc(400), *f3 = malloc(400);
        free(f1);
        free(f2);
        void *merged = malloc(820);
#ifdef CHECK_NPK
        CHECK(merged == f1, "st immediate coalesce", (uintptr_t)merged, (uintptr_t)f1);
#else
        CHECK(merged != NULL, "st coalesce alloc", 0, 0);
#endif
        free(merged);
        free(f3);
    }

    /* Stream hot paths (fputc, fgetc, fread, fwrite, getline across 4096 boundary) */
    {
        FILE *f = tmpfile();
        CHECK(f != NULL, "tmpfile", 0, 0);
        for (int i = 0; i < 5000; ++i) {
            int ch = (i == 4097 || i == 4999) ? '\n' : ('a' + (i % 26));
            CHECK(fputc(ch, f) == ch, "fputc stream", (size_t)i, (size_t)ch);
        }
        rewind(f);
        for (int i = 0; i < 100; ++i) {
            int expect = 'a' + (i % 26);
            CHECK(fgetc(f) == expect, "fgetc stream", (size_t)i, (size_t)expect);
        }
        rewind(f);
        char *line = NULL;
        size_t cap = 0;
        ssize_t r1 = getline(&line, &cap, f);
        CHECK(r1 == 4098 && line[4097] == '\n' && line[4098] == '\0', "getline >4096", (size_t)r1, cap);
        ssize_t r2 = getline(&line, &cap, f);
        CHECK(r2 == 902 && line[901] == '\n' && line[902] == '\0', "getline second", (size_t)r2, cap);
        ssize_t r3 = getline(&line, &cap, f);
        CHECK(r3 == -1 && feof(f), "getline eof", (size_t)r3, 0);
        free(line);

        /* Hold flockfile while single-threaded, then spawn first worker thread! */
        flockfile(f);
        LockHandoff lh = { f, 0, 0 };
        pthread_t th;
        CHECK(pthread_create(&th, NULL, lock_worker, &lh) == 0, "pthread_create handoff", 0, 0);
        while (!__atomic_load_n(&lh.tried, __ATOMIC_ACQUIRE)) sched_yield();
        CHECK(__atomic_load_n(&lh.acquired, __ATOMIC_ACQUIRE) == 0, "worker must wait", 0, 0);
        funlockfile(f);
        CHECK(pthread_join(th, NULL) == 0, "pthread_join handoff", 0, 0);
        CHECK(__atomic_load_n(&lh.acquired, __ATOMIC_ACQUIRE) == 1, "worker acquired after unlock", 0, 0);
        CHECK(fclose(f) == 0, "fclose stream", 0, 0);
    }

    /* Multi-threaded tcache stress (8 concurrent workers) */
    {
        pthread_t workers[8];
        for (int i = 0; i < 8; ++i)
            CHECK(pthread_create(&workers[i], NULL, tcache_worker, (void *)(uintptr_t)i) == 0, "spawn worker", (size_t)i, 0);
        for (int i = 0; i < 8; ++i)
            CHECK(pthread_join(workers[i], NULL) == 0, "join worker", (size_t)i, 0);
    }

    /* Short-lived threads exercising __npk_tcache_flush() on exit */
    for (int i = 0; i < 24; ++i) {
        pthread_t t;
        CHECK(pthread_create(&t, NULL, short_lived_worker, NULL) == 0, "spawn short", (size_t)i, 0);
        CHECK(pthread_join(t, NULL) == 0, "join short", (size_t)i, 0);
    }

    /* Fork while parent tcache is populated */
    {
        void *a = malloc(64), *b = malloc(2049);
        free(a);
        free(b);
        pid_t pid = fork();
        CHECK(pid >= 0, "fork tcache", 0, 0);
        if (pid == 0) {
            void *p = malloc(64);
            void *q = malloc(2049);
            CHECK(p && q, "child tcache alloc", 0, 0);
            memset(p, 0x33, 64);
            memset(q, 0x44, 2049);
            free(p);
            free(q);
            _exit(0);
        }
        int st = 0;
        CHECK(waitpid(pid, &st, 0) == pid && WIFEXITED(st) && WEXITSTATUS(st) == 0, "child tcache ok", (size_t)st, 0);
    }

#ifdef CHECK_NPK
    /* Multi-threaded double-free and C23 free_sized/free_aligned_sized trap checks */
    expect_trap(trap_mt_double_free, "mt double free must trap 125");
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L
    expect_trap(trap_mt_free_sized, "mt free_sized mismatch must trap 125");
    expect_trap(trap_mt_free_aligned_sized, "mt free_aligned_sized mismatch must trap 125");
#endif
#endif

    puts("perf_guards ok");
    return 0;
}
