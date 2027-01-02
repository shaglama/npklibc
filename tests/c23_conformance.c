/* Strict ISO/IEC 9899:2024 (C23) conformance checks for Package 803. */
#include <assert.h>
#include <complex.h>
#include <errno.h>
#include <fenv.h>
#include <float.h>
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <stdalign.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdbit.h>
#include <stdbool.h>
#include <stdckdint.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tgmath.h>
#include <time.h>
#include <uchar.h>
#include <wchar.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "fail %s:%d: %s (errno=%d)\n", __FILE__, __LINE__, #cond, errno); \
        return 1; \
    } \
} while (0)

/* 1. All 15 C23 __STDC_VERSION_*_H__ header version macros. */
static_assert(__STDC_VERSION__ >= 202311L, "must compile as C23");
static_assert(__STDC_VERSION_FENV_H__ == 202311L, "fenv.h version");
static_assert(__STDC_VERSION_FLOAT_H__ == 202311L, "float.h version");
static_assert(__STDC_VERSION_LIMITS_H__ == 202311L, "limits.h version");
static_assert(__STDC_VERSION_MATH_H__ == 202311L, "math.h version");
static_assert(__STDC_VERSION_STDARG_H__ == 202311L, "stdarg.h version");
static_assert(__STDC_VERSION_STDATOMIC_H__ == 202311L, "stdatomic.h version");
static_assert(__STDC_VERSION_STDBIT_H__ == 202311L, "stdbit.h version");
static_assert(__STDC_VERSION_STDCKDINT_H__ == 202311L, "stdckdint.h version");
static_assert(__STDC_VERSION_STDDEF_H__ == 202311L, "stddef.h version");
static_assert(__STDC_VERSION_STDINT_H__ == 202311L, "stdint.h version");
static_assert(__STDC_VERSION_STDLIB_H__ == 202311L, "stdlib.h version");
static_assert(__STDC_VERSION_STRING_H__ == 202311L, "string.h version");
static_assert(__STDC_VERSION_TIME_H__ == 202311L, "time.h version");
static_assert(__STDC_VERSION_UCHAR_H__ == 202311L, "uchar.h version");
static_assert(__STDC_VERSION_WCHAR_H__ == 202311L, "wchar.h version");

/* 2. Removed C17 macros must stay hidden in C23. */
#ifdef ATOMIC_VAR_INIT
#error "ATOMIC_VAR_INIT was removed in C23"
#endif
#ifdef alignas
#error "alignas is a keyword in C23"
#endif
#ifdef alignof
#error "alignof is a keyword in C23"
#endif
#ifdef __alignas_is_defined
#error "__alignas_is_defined was removed in C23"
#endif
#ifdef __alignof_is_defined
#error "__alignof_is_defined was removed in C23"
#endif
#ifdef bool
#error "bool is a keyword in C23"
#endif
#ifdef static_assert
#error "static_assert is a keyword in C23"
#endif

/* 3. Width macros in <limits.h> and <stdint.h>. */
static_assert(BOOL_WIDTH == 1, "BOOL_WIDTH");
static_assert(CHAR_WIDTH == 8 && SCHAR_WIDTH == 8 && UCHAR_WIDTH == 8, "char widths");
static_assert(SHRT_WIDTH == 16 && USHRT_WIDTH == 16, "short widths");
static_assert(INT_WIDTH == 32 && UINT_WIDTH == 32, "int widths");
static_assert(LONG_WIDTH == 64 && ULONG_WIDTH == 64, "long widths");
static_assert(LLONG_WIDTH == 64 && ULLONG_WIDTH == 64, "llong widths");
static_assert(INT8_WIDTH == 8 && UINT8_WIDTH == 8, "8-bit widths");
static_assert(INT_LEAST8_WIDTH == 8 && UINT_LEAST8_WIDTH == 8, "least8 widths");
static_assert(INT_FAST8_WIDTH == 8 && UINT_FAST8_WIDTH == 8, "fast8 widths");
static_assert(INT16_WIDTH == 16 && UINT16_WIDTH == 16, "16-bit widths");
static_assert(INT_LEAST16_WIDTH == 16 && UINT_LEAST16_WIDTH == 16, "least16 widths");
static_assert(INT_FAST16_WIDTH == (int)(sizeof(int_fast16_t) * CHAR_BIT) && UINT_FAST16_WIDTH == (int)(sizeof(uint_fast16_t) * CHAR_BIT), "fast16 widths");
static_assert(INT32_WIDTH == 32 && UINT32_WIDTH == 32, "32-bit widths");
static_assert(INT_LEAST32_WIDTH == 32 && UINT_LEAST32_WIDTH == 32, "least32 widths");
static_assert(INT_FAST32_WIDTH == (int)(sizeof(int_fast32_t) * CHAR_BIT) && UINT_FAST32_WIDTH == (int)(sizeof(uint_fast32_t) * CHAR_BIT), "fast32 widths");
#ifdef CHECK_NPK
static_assert(INT_FAST16_WIDTH == 16 && UINT_FAST16_WIDTH == 16, "npk fast16 widths");
static_assert(INT_FAST32_WIDTH == 32 && UINT_FAST32_WIDTH == 32, "npk fast32 widths");
#endif
static_assert(INT64_WIDTH == 64 && UINT64_WIDTH == 64, "64-bit widths");
static_assert(INT_LEAST64_WIDTH == 64 && UINT_LEAST64_WIDTH == 64, "least64 widths");
static_assert(INT_FAST64_WIDTH == 64 && UINT_FAST64_WIDTH == 64, "fast64 widths");
static_assert(INTPTR_WIDTH == 64 && UINTPTR_WIDTH == 64, "ptr widths");
static_assert(INTMAX_WIDTH == 64 && UINTMAX_WIDTH == 64, "max widths");
static_assert(PTRDIFF_WIDTH == 64 && SIZE_WIDTH == 64, "ptrdiff/size widths");
static_assert(SIG_ATOMIC_WIDTH == 32 && WCHAR_WIDTH == 32 && WINT_WIDTH == 32, "misc widths");

/* 4. <stdbit.h> endianness and <stdatomic.h> char8_t lock-free. */
static_assert(__STDC_ENDIAN_LITTLE__ != __STDC_ENDIAN_BIG__, "endian macros distinct");
static_assert(__STDC_ENDIAN_NATIVE__ == __STDC_ENDIAN_LITTLE__, "x86-64 little endian");
static_assert(ATOMIC_CHAR8_T_LOCK_FREE == 2, "atomic_char8_t lock-free");
static_assert(sizeof(atomic_char8_t) == 1, "atomic_char8_t size");
static_assert(sizeof(nullptr_t) == sizeof(void *), "nullptr_t size");
static_assert(TIME_UTC > 0 && TIME_MONOTONIC > 0 && TIME_ACTIVE > 0 && TIME_THREAD_ACTIVE > 0, "TIME_* positive");
static_assert(TIME_UTC != TIME_MONOTONIC && TIME_UTC != TIME_ACTIVE && TIME_UTC != TIME_THREAD_ACTIVE, "TIME_* unique 1");
static_assert(TIME_MONOTONIC != TIME_ACTIVE && TIME_MONOTONIC != TIME_THREAD_ACTIVE && TIME_ACTIVE != TIME_THREAD_ACTIVE, "TIME_* unique 2");

static unsigned ref_clz(unsigned long long x, unsigned w) {
    unsigned long long m = (w == 64) ? ~0ULL : ((1ULL << w) - 1ULL);
    x &= m;
    if (x == 0) return w;
    unsigned n = 0;
    for (unsigned i = w; i > 0; i--) {
        if ((x >> (i - 1)) & 1ULL) break;
        n++;
    }
    return n;
}

static unsigned ref_ctz(unsigned long long x, unsigned w) {
    unsigned long long m = (w == 64) ? ~0ULL : ((1ULL << w) - 1ULL);
    x &= m;
    if (x == 0) return w;
    unsigned n = 0;
    while ((x & 1ULL) == 0) { x >>= 1; n++; }
    return n;
}

static unsigned ref_pop(unsigned long long x, unsigned w) {
    unsigned long long m = (w == 64) ? ~0ULL : ((1ULL << w) - 1ULL);
    x &= m;
    unsigned n = 0;
    while (x) { x &= x - 1; n++; }
    return n;
}

static unsigned long long ref_floor(unsigned long long x, unsigned w) {
    unsigned long long m = (w == 64) ? ~0ULL : ((1ULL << w) - 1ULL);
    x &= m;
    if (x == 0) return 0;
    unsigned bw = w - ref_clz(x, w);
    return 1ULL << (bw - 1);
}

static unsigned long long ref_ceil(unsigned long long x, unsigned w) {
    unsigned long long m = (w == 64) ? ~0ULL : ((1ULL << w) - 1ULL);
    x &= m;
    if (x <= 1) return 1;
    unsigned bw = w - ref_clz(x - 1, w);
    return (bw >= w) ? 0 : (1ULL << bw);
}

static int stdbit_evals;
static unsigned int stdbit_once(unsigned int v) {
    stdbit_evals++;
    return v;
}

#define CHECK_STDBIT_TYPE(T, sfx, W, ...) do { \
    const T vals[] = { __VA_ARGS__ }; \
    unsigned (*volatile f_lz)(T) = stdc_leading_zeros_##sfx; \
    unsigned (*volatile f_lo)(T) = stdc_leading_ones_##sfx; \
    unsigned (*volatile f_tz)(T) = stdc_trailing_zeros_##sfx; \
    unsigned (*volatile f_to)(T) = stdc_trailing_ones_##sfx; \
    unsigned (*volatile f_flz)(T) = stdc_first_leading_zero_##sfx; \
    unsigned (*volatile f_flo)(T) = stdc_first_leading_one_##sfx; \
    unsigned (*volatile f_ftz)(T) = stdc_first_trailing_zero_##sfx; \
    unsigned (*volatile f_fto)(T) = stdc_first_trailing_one_##sfx; \
    unsigned (*volatile f_cz)(T) = stdc_count_zeros_##sfx; \
    unsigned (*volatile f_co)(T) = stdc_count_ones_##sfx; \
    bool (*volatile f_sb)(T) = stdc_has_single_bit_##sfx; \
    unsigned (*volatile f_bw)(T) = stdc_bit_width_##sfx; \
    T (*volatile f_bf)(T) = stdc_bit_floor_##sfx; \
    T (*volatile f_bc)(T) = stdc_bit_ceil_##sfx; \
    static_assert(_Generic(stdc_leading_zeros((T)1), unsigned int: 1, default: 0), "lz ret"); \
    static_assert(_Generic(stdc_has_single_bit((T)1), bool: 1, default: 0), "sb ret"); \
    static_assert(_Generic(stdc_bit_floor((T)1), T: 1, default: 0), "bf ret"); \
    static_assert(_Generic(stdc_bit_ceil((T)1), T: 1, default: 0), "bc ret"); \
    for (size_t i = 0; i < sizeof(vals) / sizeof(vals[0]); i++) { \
        T x = vals[i]; \
        unsigned long long u = (unsigned long long)x; \
        unsigned long long inv = ~u; \
        unsigned lz = ref_clz(u, W), lo = ref_clz(inv, W); \
        unsigned tz = ref_ctz(u, W), to = ref_ctz(inv, W); \
        unsigned co = ref_pop(u, W), cz = W - co; \
        unsigned flz = (lo == W) ? 0 : lo + 1; \
        unsigned flo = (lz == W) ? 0 : lz + 1; \
        unsigned ftz = (to == W) ? 0 : to + 1; \
        unsigned fto = (tz == W) ? 0 : tz + 1; \
        bool sb = (co == 1); \
        unsigned bw = W - lz; \
        T bf = (T)ref_floor(u, W); \
        T bc = (T)ref_ceil(u, W); \
        CHECK(stdc_leading_zeros(x) == lz && f_lz(x) == lz); \
        CHECK(stdc_leading_ones(x) == lo && f_lo(x) == lo); \
        CHECK(stdc_trailing_zeros(x) == tz && f_tz(x) == tz); \
        CHECK(stdc_trailing_ones(x) == to && f_to(x) == to); \
        CHECK(stdc_first_leading_zero(x) == flz && f_flz(x) == flz); \
        CHECK(stdc_first_leading_one(x) == flo && f_flo(x) == flo); \
        CHECK(stdc_first_trailing_zero(x) == ftz && f_ftz(x) == ftz); \
        CHECK(stdc_first_trailing_one(x) == fto && f_fto(x) == fto); \
        CHECK(stdc_count_zeros(x) == cz && f_cz(x) == cz); \
        CHECK(stdc_count_ones(x) == co && f_co(x) == co); \
        CHECK(stdc_has_single_bit(x) == sb && f_sb(x) == sb); \
        CHECK(stdc_bit_width(x) == bw && f_bw(x) == bw); \
        CHECK(stdc_bit_floor(x) == bf && f_bf(x) == bf); \
        CHECK(stdc_bit_ceil(x) == bc && f_bc(x) == bc); \
    } \
} while (0)

static int check_stdbit(void) {
    CHECK_STDBIT_TYPE(unsigned char, uc, 8, 0, 1, 2, 3, 0x55, 0x7f, 0x80, 0x81, 0xfe, 0xff);
    CHECK_STDBIT_TYPE(unsigned short, us, 16, 0, 1, 2, 3, 0x00ff, 0x5555, 0x7fff, 0x8000, 0x8001, 0xfffe, 0xffff);
    CHECK_STDBIT_TYPE(unsigned int, ui, 32, 0u, 1u, 2u, 3u, 0x00010000u, 0x55555555u, 0x7fffffffu, 0x80000000u, 0x80000001u, 0xfffffffeu, 0xffffffffu);
    CHECK_STDBIT_TYPE(unsigned long, ul, 64, 0UL, 1UL, 2UL, 3UL, 1UL << 32, 0x5555555555555555UL, 0x7fffffffffffffffUL, 0x8000000000000000UL, 0x8000000000000001UL, 0xfffffffffffffffeUL, ~0UL);
    CHECK_STDBIT_TYPE(unsigned long long, ull, 64, 0ULL, 1ULL, 2ULL, 3ULL, 1ULL << 62, 0xaaaaaaaaaaaaaaaaULL, 0x7fffffffffffffffULL, 0x8000000000000000ULL, 0x8000000000000001ULL, 0xfffffffffffffffeULL, ~0ULL);

    /* Explicit C23 overflow-to-0 cases for stdc_bit_ceil. */
    CHECK(stdc_bit_ceil((unsigned char)129) == 0);
    CHECK(stdc_bit_ceil((unsigned short)0x8001u) == 0);
    CHECK(stdc_bit_ceil(0x80000001u) == 0);
    CHECK(stdc_bit_ceil((1UL << 63) + 1UL) == 0);
    CHECK(stdc_bit_ceil((1ULL << 63) + 1ULL) == 0);

    /* Each type-generic macro must evaluate its operand exactly once. */
    stdbit_evals = 0;
    CHECK(stdc_leading_zeros(stdbit_once(8u)) == 28u && stdbit_evals == 1);
    CHECK(stdc_leading_ones(stdbit_once(0xf0000000u)) == 4u && stdbit_evals == 2);
    CHECK(stdc_trailing_zeros(stdbit_once(8u)) == 3u && stdbit_evals == 3);
    CHECK(stdc_trailing_ones(stdbit_once(7u)) == 3u && stdbit_evals == 4);
    CHECK(stdc_first_leading_zero(stdbit_once(0x80000000u)) == 2u && stdbit_evals == 5);
    CHECK(stdc_first_leading_one(stdbit_once(0x40000000u)) == 2u && stdbit_evals == 6);
    CHECK(stdc_first_trailing_zero(stdbit_once(3u)) == 3u && stdbit_evals == 7);
    CHECK(stdc_first_trailing_one(stdbit_once(4u)) == 3u && stdbit_evals == 8);
    CHECK(stdc_count_zeros(stdbit_once(0xffff0000u)) == 16u && stdbit_evals == 9);
    CHECK(stdc_count_ones(stdbit_once(0x5555u)) == 8u && stdbit_evals == 10);
    CHECK(stdc_has_single_bit(stdbit_once(16u)) == true && stdbit_evals == 11);
    CHECK(stdc_bit_width(stdbit_once(16u)) == 5u && stdbit_evals == 12);
    CHECK(stdc_bit_floor(stdbit_once(20u)) == 16u && stdbit_evals == 13);
    CHECK(stdc_bit_ceil(stdbit_once(20u)) == 32u && stdbit_evals == 14);
    return 0;
}

static int check_stdckdint(void) {
    int si = 0;
    unsigned int ui = 0;
    long long sll = 0;
    unsigned long long ull = 0;
    signed char sc = 0;

    static_assert(_Generic(ckd_add(&si, 1, 2), bool: 1, default: 0), "ckd_add returns bool");
    static_assert(_Generic(ckd_sub(&si, 1, 2), bool: 1, default: 0), "ckd_sub returns bool");
    static_assert(_Generic(ckd_mul(&si, 1, 2), bool: 1, default: 0), "ckd_mul returns bool");

    CHECK(!ckd_add(&si, 100, 200) && si == 300);
    CHECK(ckd_add(&si, INT_MAX, 1) && si == INT_MIN);
    CHECK(ckd_add(&si, INT_MIN, -1) && si == INT_MAX);

    CHECK(!ckd_sub(&si, 50, 75) && si == -25);
    CHECK(ckd_sub(&si, INT_MIN, 1) && si == INT_MAX);
    CHECK(ckd_sub(&si, INT_MAX, -1) && si == INT_MIN);

    CHECK(!ckd_mul(&si, -30000, 30000) && si == -900000000);
    CHECK(ckd_mul(&si, INT_MIN, -1) && si == INT_MIN);
    CHECK(ckd_mul(&si, 50000, 50000));

    CHECK(!ckd_add(&ui, UINT_MAX - 10u, 10u) && ui == UINT_MAX);
    CHECK(ckd_add(&ui, UINT_MAX, 1u) && ui == 0u);
    CHECK(ckd_sub(&ui, 0u, 1u) && ui == UINT_MAX);
    CHECK(!ckd_mul(&ui, 65535u, 65537u) && ui == 0xffffffffu);
    CHECK(ckd_mul(&ui, 65536u, 65536u) && ui == 0u);

    /* Mixed widths and signs. */
    CHECK(!ckd_add(&ui, -1, 1) && ui == 0u);
    CHECK(ckd_add(&ui, -2, 1) && ui == UINT_MAX);
    CHECK(!ckd_add(&sc, 60, 67) && sc == 127);
    CHECK(ckd_add(&sc, 100, 100) && sc == -56);
    CHECK(!ckd_mul(&sll, INT_MAX, INT_MAX) && sll == (long long)INT_MAX * (long long)INT_MAX);
    CHECK(ckd_mul(&sll, LLONG_MAX, 2) && sll == -2LL);
    CHECK(!ckd_add(&ull, ULLONG_MAX - 1ULL, 1ULL) && ull == ULLONG_MAX);
    CHECK(ckd_add(&ull, ULLONG_MAX, 1ULL) && ull == 0ULL);
    return 0;
}

static int check_memset_explicit(void) {
    unsigned char buf[2100];
    const size_t sizes[] = { 0, 1, 7, 16, 63, 64, 65, 2047, 2048, 2049 };
    void *(*volatile fn)(void *, int, size_t) = memset_explicit;
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        size_t n = sizes[i];
        memset(buf, 0xCC, sizeof buf);
        unsigned char *target = buf + 16;
        void *ret = (i & 1) ? fn(target, 0x15A, n) : memset_explicit(target, 0x15A, n);
        CHECK(ret == target);
        for (size_t k = 0; k < 16; k++) CHECK(buf[k] == 0xCC);
        for (size_t k = 0; k < n; k++) CHECK(target[k] == 0x5A);
        for (size_t k = 0; k < 16; k++) CHECK(target[n + k] == 0xCC);
    }
    return 0;
}

static int check_allocator(void) {
    /* NULL frees are no-ops even with arbitrary size/alignment. */
    free_sized(nullptr, 0);
    free_sized(nullptr, 4096);
    free_aligned_sized(nullptr, 0, 0);
    free_aligned_sized(nullptr, 3, 999);

    void *p0 = malloc(0);
    CHECK(p0 != nullptr);
    free_sized(p0, 0);

    void *p1 = malloc(37);
    CHECK(p1 != nullptr && memalignment(p1) >= 16);
    free_sized(p1, 37);

    void *plarge = malloc(80000);
    CHECK(plarge != nullptr && memalignment(plarge) >= 16);
    free_sized(plarge, 80000);

    void *pc0 = calloc(0, 17);
    CHECK(pc0 != nullptr);
    free_sized(pc0, 0);

    void *pc = calloc(13, 29);
    CHECK(pc != nullptr);
    free_sized(pc, 13 * 29);

    unsigned char *pr = malloc(128);
    CHECK(pr != nullptr);
    for (int i = 0; i < 128; i++) pr[i] = (unsigned char)i;
    pr = realloc(pr, 40);
    CHECK(pr != nullptr && pr[39] == 39);
    pr = realloc(pr, 400);
    CHECK(pr != nullptr && pr[39] == 39);
    free_sized(pr, 400);

    const size_t aligns[] = { 1, 8, 16, 64, 256, 4096 };
    const size_t reqs[] = { 0, 19, 33, 64, 512, 5000 };
    for (size_t i = 0; i < sizeof(aligns) / sizeof(aligns[0]); i++) {
        void *pa = aligned_alloc(aligns[i], reqs[i]);
        CHECK(pa != nullptr);
        CHECK(((uintptr_t)pa & (aligns[i] - 1)) == 0);
        CHECK(memalignment(pa) >= aligns[i]);
        free_aligned_sized(pa, aligns[i], reqs[i]);
    }

    /* memalignment edge cases. */
    alignas(64) unsigned char arr[128];
    CHECK(memalignment(nullptr) == 0);
    CHECK(memalignment(arr) >= 64);
    CHECK(memalignment(arr + 1) == 1);
    CHECK(memalignment(arr + 2) == 2);
    CHECK(memalignment(arr + 6) == 2);
    CHECK(memalignment(arr + 12) == 4);
    CHECK(memalignment(arr + 24) == 8);
    CHECK(memalignment((const void *)(uintptr_t)0x1000u) == 0x1000u);
    CHECK(memalignment((const void *)((uintptr_t)1u << 63)) == ((size_t)1u << 63));
    return 0;
}

static int check_strfrom(void) {
    const char *fmts[] = { "%a", "%A", "%e", "%E", "%f", "%F", "%g", "%G",
                           "%.f", "%.0f", "%.1e", "%.3g", "%.6f", "%.12a", "%.20e" };
    const float fvals[] = { 0.0f, -0.0f, 1.5f, -1234.5f, FLT_TRUE_MIN, FLT_MAX, INFINITY, -INFINITY, NAN };
    const double dvals[] = { 0.0, -0.0, 1.5, -12345.6789, DBL_TRUE_MIN, DBL_MAX, INFINITY, -INFINITY, NAN };
    const long double lvals[] = { 0.0L, -0.0L, 1.5L, -12345.6789012345L, LDBL_TRUE_MIN, LDBL_MAX, (long double)INFINITY, -(long double)INFINITY, (long double)NAN };
    const int modes[] = { FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO };

    char a[256], b[256];
    for (size_t m = 0; m < sizeof(modes) / sizeof(modes[0]); m++) {
        CHECK(fesetround(modes[m]) == 0);
        for (size_t fi = 0; fi < sizeof(fmts) / sizeof(fmts[0]); fi++) {
            const char *fmt = fmts[fi];
            char lfmt[32];
            size_t flen = strlen(fmt);
            memcpy(lfmt, fmt, flen - 1);
            lfmt[flen - 1] = 'L';
            lfmt[flen] = fmt[flen - 1];
            lfmt[flen + 1] = '\0';

            for (size_t vi = 0; vi < sizeof(fvals) / sizeof(fvals[0]); vi++) {
                int r1 = strfromf(a, sizeof a, fmt, fvals[vi]);
                int r2 = snprintf(b, sizeof b, fmt, (double)fvals[vi]);
                CHECK(r1 == r2 && strcmp(a, b) == 0);
            }
            for (size_t vi = 0; vi < sizeof(dvals) / sizeof(dvals[0]); vi++) {
                int r1 = strfromd(a, sizeof a, fmt, dvals[vi]);
                int r2 = snprintf(b, sizeof b, fmt, dvals[vi]);
                CHECK(r1 == r2 && strcmp(a, b) == 0);
            }
            for (size_t vi = 0; vi < sizeof(lvals) / sizeof(lvals[0]); vi++) {
                int r1 = strfroml(a, sizeof a, fmt, lvals[vi]);
                int r2 = snprintf(b, sizeof b, lfmt, lvals[vi]);
                CHECK(r1 == r2 && strcmp(a, b) == 0);
            }
        }
    }
    CHECK(fesetround(FE_TONEAREST) == 0);

    /* Sizing (n == 0, NULL) and truncation with canary byte preservation. */
    CHECK(strfromd(nullptr, 0, "%.3f", -0.0) == 6);
    CHECK(strfromf(nullptr, 0, "%.2f", 12.25f) == 5);
    CHECK(strfroml(nullptr, 0, "%.4f", 3.5L) == 6);

    char tiny[12];
    memset(tiny, 0x55, sizeof tiny);
    CHECK(strfromd(tiny, 1, "%.3f", 12.345) == 6);
    CHECK(tiny[0] == '\0' && tiny[1] == 0x55);
    memset(tiny, 0x55, sizeof tiny);
    CHECK(strfromd(tiny, 5, "%.3f", 12.345) == 6);
    CHECK(strcmp(tiny, "12.3") == 0 && tiny[5] == 0x55);

#ifdef CHECK_NPK
    /* Reject invalid strfrom* format strings cleanly with -1 and EINVAL. */
    const char *bad[] = { "", "f", "%", "%d", "%+f", "%10f", "%-f", "%#g", "%.*f", "%Lf", "%.3Lf", "%.3fx" };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        errno = 0;
        CHECK(strfromd(a, sizeof a, bad[i], 1.0) == -1 && errno == EINVAL);
        errno = 0;
        CHECK(strfromf(a, sizeof a, bad[i], 1.0f) == -1 && errno == EINVAL);
        errno = 0;
        CHECK(strfroml(a, sizeof a, bad[i], 1.0L) == -1 && errno == EINVAL);
    }
#endif
    return 0;
}

static int check_fenv_and_float(void) {
    CHECK(FLT_NORM_MAX == FLT_MAX);
    CHECK(DBL_NORM_MAX == DBL_MAX);
    CHECK(LDBL_NORM_MAX == LDBL_MAX);

    /* Signaling NaNs must be NaN and raise FE_INVALID on arithmetic. */
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);
    volatile float sf = FLT_SNAN;
    volatile float rf = sf + 1.0f;
    CHECK(isnan(rf) && (fetestexcept(FE_INVALID) & FE_INVALID) != 0);

    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);
    volatile double sd = DBL_SNAN;
    volatile double rd = sd + 1.0;
    CHECK(isnan(rd) && (fetestexcept(FE_INVALID) & FE_INVALID) != 0);

    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);
    volatile long double sl = LDBL_SNAN;
    volatile long double rl = sl + 1.0L;
    CHECK(isnan(rl) && (fetestexcept(FE_INVALID) & FE_INVALID) != 0);

    /* C23 fesetexcept and fetestexceptflag. */
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);
    CHECK(fetestexcept(FE_ALL_EXCEPT) == 0);
    CHECK(fesetexcept(FE_OVERFLOW | FE_INEXACT) == 0);
    CHECK(fetestexcept(FE_ALL_EXCEPT) == (FE_OVERFLOW | FE_INEXACT));
    CHECK(fesetexcept(FE_UNDERFLOW) == 0);
    CHECK(fetestexcept(FE_ALL_EXCEPT) == (FE_OVERFLOW | FE_UNDERFLOW | FE_INEXACT));
    CHECK(fesetexcept(0) == 0);
    CHECK(fetestexcept(FE_ALL_EXCEPT) == (FE_OVERFLOW | FE_UNDERFLOW | FE_INEXACT));

    fexcept_t saved = 0;
    CHECK(fegetexceptflag(&saved, FE_ALL_EXCEPT) == 0);
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);
    CHECK(fetestexcept(FE_ALL_EXCEPT) == 0);
    CHECK(fetestexceptflag(&saved, FE_OVERFLOW | FE_DIVBYZERO) == FE_OVERFLOW);
    CHECK(fetestexceptflag(&saved, FE_INVALID) == 0);
    CHECK(fetestexceptflag(&saved, FE_ALL_EXCEPT) == (FE_OVERFLOW | FE_UNDERFLOW | FE_INEXACT));
    return 0;
}

static int check_time(void) {
    const int bases[] = { TIME_UTC, TIME_MONOTONIC, TIME_ACTIVE, TIME_THREAD_ACTIVE };
    for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]); i++) {
        int b = bases[i];
        struct timespec ts = { -1, -1 }, res = { -1, -1 };
        errno = 0;
        CHECK(timespec_get(&ts, b) == b && errno == 0);
        CHECK(ts.tv_nsec >= 0 && ts.tv_nsec < 1000000000L);
        CHECK(timespec_getres(&res, b) == b && errno == 0);
        CHECK(res.tv_sec > 0 || res.tv_nsec > 0);
        CHECK(timespec_getres(nullptr, b) == b && errno == 0);
    }
    struct timespec m1 = { 0, 0 }, m2 = { 0, 0 };
    CHECK(timespec_get(&m1, TIME_MONOTONIC) == TIME_MONOTONIC);
    CHECK(timespec_get(&m2, TIME_MONOTONIC) == TIME_MONOTONIC);
    CHECK(m2.tv_sec > m1.tv_sec || (m2.tv_sec == m1.tv_sec && m2.tv_nsec >= m1.tv_nsec));

    struct timespec bad = { 99, 99 };
    errno = 0;
    CHECK(timespec_get(&bad, 0) == 0);
    CHECK(timespec_get(&bad, 99) == 0);
    CHECK(timespec_getres(&bad, 0) == 0);
    CHECK(timespec_getres(nullptr, 99) == 0);
#ifdef CHECK_NPK
    CHECK(errno == 0);
#endif
    return 0;
}

static int scan_wrap(const char *s, const char *fmt, ...) {
    va_list ap;
    va_start(ap);
    int rc = vsscanf(s, fmt, ap);
    va_end(ap);
    return rc;
}

static int wscan_wrap(const wchar_t *s, const wchar_t *fmt, ...) {
    va_list ap;
    va_start(ap);
    int rc = vswscanf(s, fmt, ap);
    va_end(ap);
    return rc;
}

static int check_binary_io(void) {
    char buf[128];
    uint8_t u8 = 0x5au;
    uint16_t u16 = 0x123u;
    uint32_t u32 = 0x2du;
    uint64_t u64 = 0x105UL;
    uint_least8_t ul8 = 0x3u;
    uint_fast16_t uf16 = 0x7u;
    uintptr_t up = 0x15u;
    uintmax_t um = 0x2au;

    int n = snprintf(buf, sizeof buf,
                     "%" PRIb8 " %#" PRIB8 " %" PRIb16 " %#" PRIB16 " %" PRIb32 " %#" PRIB32 " %" PRIb64 " %#" PRIB64,
                     u8, u8, u16, u16, u32, u32, u64, u64);
    CHECK(n > 0 && strcmp(buf, "1011010 0B1011010 100100011 0B100100011 101101 0B101101 100000101 0B100000101") == 0);

    n = snprintf(buf, sizeof buf, "%" PRIbLEAST8 " %" PRIBFAST16 " %" PRIbPTR " %" PRIBMAX, ul8, uf16, up, um);
    CHECK(n > 0 && strcmp(buf, "11 111 10101 101010") == 0);

    uint8_t r8 = 0; uint16_t r16 = 0; uint32_t r32 = 0; uint64_t r64 = 0;
    uint_least8_t rl8 = 0; uint_fast16_t rf16 = 0; uintptr_t rp = 0; uintmax_t rm = 0;
    CHECK(sscanf("1011010 0b100100011 0B101101 100000101",
                 "%" SCNb8 " %" SCNb16 " %" SCNb32 " %" SCNb64,
                 &r8, &r16, &r32, &r64) == 4);
    CHECK(r8 == u8 && r16 == u16 && r32 == u32 && r64 == u64);

    CHECK(sscanf("0b11 0B111 10101 0b101010",
                 "%" SCNbLEAST8 " %" SCNbFAST16 " %" SCNbPTR " %" SCNbMAX,
                 &rl8, &rf16, &rp, &rm) == 4);
    CHECK(rl8 == ul8 && rf16 == uf16 && rp == up && rm == um);

    /* C23 %i binary 0b/0B parsing in sscanf, vsscanf, swscanf, vswscanf, fscanf, fwscanf. */
    int a = -1, b = -1, c = -1, d = -1, e = -1;
    CHECK(sscanf("0b101101 -0B1101 +0b0 0x1f 077", "%i %i %i %i %i", &a, &b, &c, &d, &e) == 5);
    CHECK(a == 45 && b == -13 && c == 0 && d == 31 && e == 63);
    CHECK(scan_wrap("0B111100", "%i", &a) == 1 && a == 60);
    CHECK(sscanf("0b", "%i", &a) == 0);

    CHECK(swscanf(L"0b101101 -0B1101 0x1f 077", L"%i %i %i %i", &a, &b, &c, &d) == 4);
    CHECK(a == 45 && b == -13 && c == 31 && d == 63);
    CHECK(wscan_wrap(L"0b10001", L"%i", &a) == 1 && a == 17);
    CHECK(swscanf(L"0B", L"%i", &a) == 0);

    FILE *fp = tmpfile();
    CHECK(fp != nullptr);
    CHECK(fputs("0b101010 0B11\n", fp) != EOF);
    rewind(fp);
    CHECK(fscanf(fp, "%i %i", &a, &b) == 2 && a == 42 && b == 3);
    CHECK(fclose(fp) == 0);

    FILE *wfp = tmpfile();
    CHECK(wfp != nullptr);
    CHECK(fputws(L"0B101010 0b101\n", wfp) >= 0);
    rewind(wfp);
    CHECK(fwscanf(wfp, L"%i %i", &a, &b) == 2 && a == 42 && b == 5);
    CHECK(fclose(wfp) == 0);
    return 0;
}

static int cmp_int(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

static int qchar_evals;
static const char *qchar_const_once(const char *s) { qchar_evals++; return s; }
static char *qchar_mut_once(char *s) { qchar_evals++; return s; }
static const wchar_t *wqchar_const_once(const wchar_t *s) { qchar_evals++; return s; }
static wchar_t *wqchar_mut_once(wchar_t *s) { qchar_evals++; return s; }

static int check_qchar(void) {
    char mstr[] = "alpha-beta-alpha";
    const char *cstr = mstr;
    wchar_t mwstr[] = L"alpha-beta-alpha";
    const wchar_t *cwstr = mwstr;
    int marr[] = { 10, 20, 30, 40 };
    const int *carr = marr;
    int key = 30;

    /* Compile-time return type verification across all 11 QChar functions. */
    static_assert(_Generic(memchr(cstr, 'b', 16), const void *: 1, default: 0), "const memchr");
    static_assert(_Generic(memchr(mstr, 'b', 16), void *: 1, default: 0), "mut memchr");
    static_assert(_Generic(strchr(cstr, 'b'), const char *: 1, default: 0), "const strchr");
    static_assert(_Generic(strchr(mstr, 'b'), char *: 1, default: 0), "mut strchr");
    static_assert(_Generic(strchr("abc", 'b'), char *: 1, default: 0), "literal strchr");
    static_assert(_Generic(strrchr(cstr, 'a'), const char *: 1, default: 0), "const strrchr");
    static_assert(_Generic(strrchr(mstr, 'a'), char *: 1, default: 0), "mut strrchr");
    static_assert(_Generic(strpbrk(cstr, "bt"), const char *: 1, default: 0), "const strpbrk");
    static_assert(_Generic(strpbrk(mstr, "bt"), char *: 1, default: 0), "mut strpbrk");
    static_assert(_Generic(strstr(cstr, "beta"), const char *: 1, default: 0), "const strstr");
    static_assert(_Generic(strstr(mstr, "beta"), char *: 1, default: 0), "mut strstr");
    static_assert(_Generic(wmemchr(cwstr, L'b', 16), const wchar_t *: 1, default: 0), "const wmemchr");
    static_assert(_Generic(wmemchr(mwstr, L'b', 16), wchar_t *: 1, default: 0), "mut wmemchr");
    static_assert(_Generic(wcschr(cwstr, L'b'), const wchar_t *: 1, default: 0), "const wcschr");
    static_assert(_Generic(wcschr(mwstr, L'b'), wchar_t *: 1, default: 0), "mut wcschr");
    static_assert(_Generic(wcschr(L"abc", L'b'), wchar_t *: 1, default: 0), "literal wcschr");
    static_assert(_Generic(wcsrchr(cwstr, L'a'), const wchar_t *: 1, default: 0), "const wcsrchr");
    static_assert(_Generic(wcsrchr(mwstr, L'a'), wchar_t *: 1, default: 0), "mut wcsrchr");
    static_assert(_Generic(wcspbrk(cwstr, L"bt"), const wchar_t *: 1, default: 0), "const wcspbrk");
    static_assert(_Generic(wcspbrk(mwstr, L"bt"), wchar_t *: 1, default: 0), "mut wcspbrk");
    static_assert(_Generic(wcsstr(cwstr, L"beta"), const wchar_t *: 1, default: 0), "const wcsstr");
    static_assert(_Generic(wcsstr(mwstr, L"beta"), wchar_t *: 1, default: 0), "mut wcsstr");
    static_assert(_Generic(bsearch(&key, carr, 4, sizeof(int), cmp_int), const void *: 1, default: 0), "const bsearch");
    static_assert(_Generic(bsearch(&key, marr, 4, sizeof(int), cmp_int), void *: 1, default: 0), "mut bsearch");
    static_assert(_Generic((strchr)(cstr, 'b'), char *: 1, default: 0), "parenthesized strchr");

    /* Runtime values and single-evaluation checks. */
    qchar_evals = 0;
    const void *cm = memchr(qchar_const_once(cstr), 'b', 16);
    void *mm = memchr(qchar_mut_once(mstr), 'b', 16);
    CHECK(cm == mstr + 6 && mm == mstr + 6 && qchar_evals == 2);

    const char *cs = strchr(qchar_const_once(cstr), 'b');
    char *ms = strchr(qchar_mut_once(mstr), 'b');
    CHECK(cs == mstr + 6 && ms == mstr + 6 && qchar_evals == 4);

    CHECK(strrchr(cstr, 'a') == mstr + 15 && strrchr(mstr, 'a') == mstr + 15);
    CHECK(strpbrk(cstr, "bt") == mstr + 6 && strpbrk(mstr, "bt") == mstr + 6);
    CHECK(strstr(cstr, "beta") == mstr + 6 && strstr(mstr, "beta") == mstr + 6);

    const wchar_t *cwm = wmemchr(wqchar_const_once(cwstr), L'b', 16);
    wchar_t *mwm = wmemchr(wqchar_mut_once(mwstr), L'b', 16);
    CHECK(cwm == mwstr + 6 && mwm == mwstr + 6 && qchar_evals == 6);
    CHECK(wcschr(cwstr, L'b') == mwstr + 6 && wcschr(mwstr, L'b') == mwstr + 6);
    CHECK(wcsrchr(cwstr, L'a') == mwstr + 15 && wcsrchr(mwstr, L'a') == mwstr + 15);
    CHECK(wcspbrk(cwstr, L"bt") == mwstr + 6 && wcspbrk(mwstr, L"bt") == mwstr + 6);
    CHECK(wcsstr(cwstr, L"beta") == mwstr + 6 && wcsstr(mwstr, L"beta") == mwstr + 6);

    const void *cb = bsearch(&key, carr, 4, sizeof(int), cmp_int);
    void *mb = bsearch(&key, marr, 4, sizeof(int), cmp_int);
    CHECK(cb == &marr[2] && mb == &marr[2]);

    /* Addressability of underlying library functions. */
    void *(*volatile p_memchr)(const void *, int, size_t) = (memchr);
    char *(*volatile p_strchr)(const char *, int) = (strchr);
    wchar_t *(*volatile p_wcschr)(const wchar_t *, wchar_t) = (wcschr);
    void *(*volatile p_bsearch)(const void *, const void *, size_t, size_t, int (*)(const void *, const void *)) = (bsearch);
    CHECK(p_memchr(cstr, 'b', 16) == mstr + 6);
    CHECK(p_strchr(cstr, 'b') == mstr + 6);
    CHECK(p_wcschr(cwstr, L'b') == mwstr + 6);
    CHECK(p_bsearch(&key, carr, 4, sizeof(int), cmp_int) == &marr[2]);
    return 0;
}

static int take_nullptr(nullptr_t np) {
    void *p = np;
    return p == nullptr;
}

static int unreachable_switch(int k) {
    switch (k) {
    case 1: return 11;
    case 2: return 22;
    default: unreachable();
    }
}

static int check_misc_c23(void) {
    /* nullptr_t and unreachable() */
    nullptr_t np = nullptr;
    CHECK(take_nullptr(np) && take_nullptr(nullptr));
    CHECK(unreachable_switch(1) == 11 && unreachable_switch(2) == 22);

    /* atomic_char8_t */
    atomic_char8_t ac8 = u8'A';
    CHECK(atomic_is_lock_free(&ac8));
    CHECK(atomic_load(&ac8) == u8'A');
    atomic_store(&ac8, u8'B');
    CHECK(atomic_exchange(&ac8, u8'C') == u8'B');
    CHECK(atomic_fetch_add(&ac8, 2) == u8'C' && atomic_load(&ac8) == u8'E');
    unsigned char expected = u8'E';
    CHECK(atomic_compare_exchange_strong(&ac8, &expected, u8'Z') && atomic_load(&ac8) == u8'Z');

    /* C23 variadic assert(...) accepts unparenthesized commas in compound literals. */
    assert((struct { int a, b; }){ 3, 4 }.a == 3);

    /* <uchar.h> char8_t round-trip + <tgmath.h> under C23. */
    char8_t c8 = 0;
    mbstate_t st = { 0 };
    CHECK(mbrtoc8(&c8, "Q", 1, &st) == 1 && c8 == u8'Q');
    double _Complex z = CMPLX(3.0, 4.0);
    CHECK(fabs(z) == 5.0);
    return 0;
}

#define NDEBUG
#include <assert.h>
static int check_ndebug_variadic_assert(void) {
    int side = 0;
    assert((struct { int a, b; }){ ++side, 2 }.a == 99);
    return side == 0;
}
#undef NDEBUG
#include <assert.h>

int main(int argc, char **argv) {
    if (argc == 2) {
        if (strcmp(argv[1], "trap-size-small") == 0) {
            void *p = malloc(32);
            if (!p) return 2;
            free_sized(p, 64);
            return 3;
        }
        if (strcmp(argv[1], "trap-size-large") == 0) {
            void *p = malloc(80000);
            if (!p) return 2;
            free_sized(p, 79999);
            return 3;
        }
        if (strcmp(argv[1], "trap-align-bad") == 0) {
            void *p = aligned_alloc(64, 64);
            if (!p) return 2;
            free_aligned_sized(p, 48, 64);
            return 3;
        }
        if (strcmp(argv[1], "trap-align-mismatch") == 0) {
            void *p = aligned_alloc(64, 64);
            if (!p) return 2;
            free_aligned_sized(p, 2 * memalignment(p), 64); /* p may have more than 64 */
            return 3;
        }
        if (strcmp(argv[1], "trap-align-size") == 0) {
            void *p = aligned_alloc(64, 64);
            if (!p) return 2;
            free_aligned_sized(p, 64, 32);
            return 3;
        }
        return 4;
    }

    if (check_stdbit()) return 1;
    if (check_stdckdint()) return 1;
    if (check_memset_explicit()) return 1;
    if (check_allocator()) return 1;
    if (check_strfrom()) return 1;
    if (check_fenv_and_float()) return 1;
    if (check_time()) return 1;
    if (check_binary_io()) return 1;
    if (check_qchar()) return 1;
    if (check_misc_c23()) return 1;
    CHECK(check_ndebug_variadic_assert());

    puts("c23 conformance ok");
    return 0;
}
