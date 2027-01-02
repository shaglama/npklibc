/* Strict ISO/IEC 9899:2018 (C17) hosted conformance checks across all 29 headers. */
#include <assert.h>
#include <complex.h>
#include <ctype.h>
#include <errno.h>
#include <fenv.h>
#include <float.h>
#include <inttypes.h>
#include <iso646.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stdalign.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdnoreturn.h>
#include <string.h>
#include <tgmath.h>
#include <threads.h>
#include <time.h>
#include <uchar.h>
#include <wchar.h>
#include <wctype.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "fail %s:%d: %s (errno=%d)\n", __FILE__, __LINE__, #cond, errno); \
        return 1; \
    } \
} while (0)

/* C17 7.15 alignment in static and automatic storage */
static alignas(64) unsigned char aligned_global[16];
static_assert(alignof(max_align_t) >= alignof(long double), "max_align_t alignment");
static_assert(__alignas_is_defined == 1 && __alignof_is_defined == 1, "stdalign macros");
static_assert(__bool_true_false_are_defined == 1, "stdbool macro");
static_assert(L_tmpnam >= 14 && TMP_MAX >= 25, "tmpnam limits");
static_assert(FOPEN_MAX >= 8 && FILENAME_MAX >= 14 && BUFSIZ >= 256, "stdio limits");
static_assert(CHAR_BIT >= 8 && MB_LEN_MAX >= 1, "limits.h minimums");
static_assert(sizeof(va_list) > 0 && sizeof(fpos_t) > 0 && sizeof(jmp_buf) > 0, "core C17 types");
#ifdef CHECK_NPK
static_assert(sizeof(enum memory_order) == sizeof(memory_order), "enum memory_order tag");
#endif

/* C17 7.3.9.3 static storage complex initializers and 7.17 atomic initializers */
static double _Complex g_cz = CMPLX(1.5, -2.5);
static float _Complex g_cf = CMPLXF(3.5f, -4.5f);
static long double _Complex g_cl = CMPLXL(5.5L, -6.5L);
static atomic_int g_ai = ATOMIC_VAR_INIT(42);
static atomic_flag g_af = ATOMIC_FLAG_INIT;

/* C17 7.23 noreturn */
static noreturn void finish_now(int code) {
    exit(code);
}

/* C17 7.16 aggregate, complex and scalar variadic arguments */
struct SmallAgg { int a; double b; };
struct LargeAgg { long a, b, c, d, e; };

static int check_varargs(int tag, ...) {
    va_list ap, cp;
    va_start(ap, tag);
    va_copy(cp, ap);
    struct SmallAgg s = va_arg(ap, struct SmallAgg);
    struct LargeAgg l = va_arg(ap, struct LargeAgg);
    double _Complex zd = va_arg(ap, double _Complex);
    float _Complex zf = va_arg(ap, float _Complex);
    long double _Complex zl = va_arg(ap, long double _Complex);
    const char *tail = va_arg(ap, const char *);
    va_end(ap);

    struct SmallAgg s2 = va_arg(cp, struct SmallAgg);
    va_end(cp);

    if (tag != 9 || s.a != 7 || s.b != 2.5 || s2.a != 7 || s2.b != 2.5) return 0;
    if (l.a != 1 || l.b != 2 || l.c != 3 || l.d != 4 || l.e != 5) return 0;
    if (creal(zd) != 3.0 || cimag(zd) != -4.0) return 0;
    if (crealf(zf) != 1.5f || cimagf(zf) != -2.5f) return 0;
    if (creall(zl) != 5.25L || cimagl(zl) != -6.75L) return 0;
    return strcmp(tail, "end") == 0;
}

/* C17 7.2.1 assert re-inclusion toggling NDEBUG */
#define NDEBUG
#include <assert.h>
static int assert_disabled(void) {
    int side = 0;
    assert(++side == 0);
    return side == 0;
}
#undef NDEBUG
#include <assert.h>
static int assert_enabled(void) {
    int side = 0;
    assert(++side == 1);
    return side == 1;
}

/* C17 7.3.1p4 #undef complex must not break <tgmath.h> dispatch */
#ifdef CHECK_NPK
#undef complex
static int tgmath_calls;
static float tg_once(void) {
    tgmath_calls++;
    return 4.0f;
}
static int check_tgmath_after_undef_complex(void) {
    int complex = 17;
    if (complex != 17) return 0;
    float _Complex fc = CMPLXF(3.0f, 4.0f);
    double _Complex dc = CMPLX(-4.0, -0.0);
    long double _Complex lc = CMPLXL(1.0L, 3.0L);
    static_assert(_Generic(sqrt(fc), float _Complex: 1, default: 0), "tgmath csqrtf");
    static_assert(_Generic(sqrt(dc), double _Complex: 1, default: 0), "tgmath csqrt");
    static_assert(_Generic(fabs(fc), float: 1, default: 0), "tgmath cabsf");
    static_assert(_Generic(fabs(lc), long double: 1, default: 0), "tgmath cabsl");
    static_assert(_Generic(pow(fc, 2), double _Complex: 1, default: 0), "tgmath cpow int promote");
    static_assert(_Generic(carg(1.0f), float: 1, default: 0), "tgmath cargf");
    static_assert(_Generic(conj(1), double _Complex: 1, default: 0), "tgmath conj int");
    static_assert(_Generic(creal(lc), long double: 1, default: 0), "tgmath creall");
    if (fabs(fc) != 5.0f) return 0;
    if (cimag(conj(lc)) != -3.0L) return 0;
    tgmath_calls = 0;
    if (sqrt(tg_once()) != 2.0f || tgmath_calls != 1) return 0;
    return 1;
}
#define complex _Complex
#endif

/* C17 7.26 threads + thread_local + call_once + tmpnam caller-buffer thread safety */
static once_flag g_once = ONCE_FLAG_INIT;
static atomic_int g_once_runs = ATOMIC_VAR_INIT(0);
static thread_local int tl_val = 11;

static void init_once(void) {
    atomic_fetch_add(&g_once_runs, 1);
}

struct WorkerOut {
    int id;
    char names[16][L_tmpnam];
};

static int tmpnam_worker(void *arg) {
    struct WorkerOut *w = arg;
    call_once(&g_once, init_once);
    if (tl_val != 11) return 1;
    tl_val = 100 + w->id;
    for (int i = 0; i < 16; i++) {
        char *r = tmpnam(w->names[i]);
        if (r != w->names[i] || r[0] == '\0' || strlen(r) >= L_tmpnam) return 2;
    }
    return tl_val == 100 + w->id ? 0 : 3;
}

#ifdef CHECK_NPK
typedef int __npk_v4si __attribute__((vector_size(16)));
static int check_vec_varargs(int n, ...) {
    va_list ap;
    va_start(ap, n);
    __npk_v4si v = va_arg(ap, __npk_v4si);
    va_end(ap);
    return v[0] + v[1] + v[2] + v[3] + n;
}
#endif

static int check_tmpnam_suite(void) {
    char buf[L_tmpnam];
    memset(buf, 0xFF, sizeof buf);
    errno = EDOM;
    char *r = tmpnam(buf);
    CHECK(r == buf);
    CHECK(errno == EDOM);
    size_t len = strlen(buf);
    CHECK(len > 0 && len < L_tmpnam);
    /* Must not have created the file */
    FILE *probe = fopen(buf, "r");
    CHECK(probe == NULL);
    /* Caller can create and remove it */
    FILE *created = fopen(buf, "wx");
    CHECK(created != NULL);
    CHECK(fputs("c17", created) >= 0 && fclose(created) == 0);
    CHECK(remove(buf) == 0);

    /* Consecutive calls must produce distinct names */
    enum { N = 128 };
    char seen[N][L_tmpnam];
    for (int i = 0; i < N; i++) {
        CHECK(tmpnam(seen[i]) == seen[i]);
        CHECK(strlen(seen[i]) > 0 && strlen(seen[i]) < L_tmpnam);
        for (int j = 0; j < i; j++) {
            CHECK(strcmp(seen[i], seen[j]) != 0);
        }
    }

    /* NULL argument uses internal static buffer */
    char *s1 = tmpnam(NULL);
    CHECK(s1 != NULL && strlen(s1) > 0 && strlen(s1) < L_tmpnam);
    char copy1[L_tmpnam];
    strcpy(copy1, s1);
    char *s2 = tmpnam(NULL);
    CHECK(s2 == s1);
    CHECK(strcmp(s2, copy1) != 0);

    /* Multithreaded caller-owned buffers must all be unique */
    thrd_t th[4];
    struct WorkerOut wo[4];
    for (int i = 0; i < 4; i++) {
        wo[i].id = i;
        CHECK(thrd_create(&th[i], tmpnam_worker, &wo[i]) == thrd_success);
    }
    for (int i = 0; i < 4; i++) {
        int rc = -1;
        CHECK(thrd_join(th[i], &rc) == thrd_success && rc == 0);
    }
    CHECK(atomic_load(&g_once_runs) == 1);
    for (int i = 0; i < 64; i++) {
        const char *a = wo[i / 16].names[i % 16];
        for (int j = 0; j < i; j++) {
            const char *b = wo[j / 16].names[j % 16];
            CHECK(strcmp(a, b) != 0);
        }
    }
    return 0;
}

static int check_iso646_and_stdalign(void) {
    /* C17 7.9 all 11 alternative operator macros */
    unsigned a = 0x5Au, b = 0x3Cu;
    CHECK((a bitand b) == 0x18u);
    CHECK((a bitor b) == 0x7Eu);
    CHECK((a xor b) == 0x66u);
    CHECK(((compl 0u) bitand 0xFFu) == 0xFFu);
    CHECK((a not_eq b) and (not (a == b)));
    CHECK((a == 0u) or (b == 0x3Cu));
    unsigned v = 0x5Au;
    v and_eq 0x3Cu;
    CHECK(v == 0x18u);
    v or_eq 0x05u;
    CHECK(v == 0x1Du);
    v xor_eq 0x0Fu;
    CHECK(v == 0x12u);

    /* C17 7.15 alignas / alignof */
    typedef struct { alignas(32) unsigned char b[8]; } aligned32_t;
    alignas(32) unsigned char local[8];
    CHECK(((uintptr_t)aligned_global % 64) == 0);
    CHECK(((uintptr_t)local % 32) == 0);
    CHECK(alignof(double) == _Alignof(double));
    CHECK(alignof(aligned32_t) == 32);
    return 0;
}

#define CHECK_QNAN_1(fn, T) do { \
    volatile T q = (T)NAN; \
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0); \
    T r = (fn)(q); \
    CHECK(isnan(r) && !fetestexcept(FE_INVALID)); \
} while (0)

#define CHECK_QNAN_2(fn, T) do { \
    volatile T q = (T)NAN, one = (T)1.5; \
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0); \
    T r1 = (fn)(q, one); \
    CHECK(isnan(r1) && !fetestexcept(FE_INVALID)); \
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0); \
    T r2 = (fn)(one, q); \
    CHECK(isnan(r2) && !fetestexcept(FE_INVALID)); \
} while (0)

/* Strict ISO C leaves this name to the program. lgamma must not touch it. */
int signgam = 5;

static int check_annex_f_math(void) {
    volatile double below = -1.5, past = -2.5;
    CHECK(lgamma(below) < 1 && signgam == 5 && lgamma(past) < 0 && signgam == 5);

    /* Quiet NaN must not raise FE_INVALID in fmin/fmax or real math families */
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);
    CHECK(fminf((float)NAN, 2.0f) == 2.0f && !fetestexcept(FE_INVALID));
    CHECK(fminf(2.0f, (float)NAN) == 2.0f && !fetestexcept(FE_INVALID));
    CHECK(fmin(NAN, 2.0) == 2.0 && !fetestexcept(FE_INVALID));
    CHECK(fmin(2.0, NAN) == 2.0 && !fetestexcept(FE_INVALID));
    CHECK(fminl((long double)NAN, 2.0L) == 2.0L && !fetestexcept(FE_INVALID));
    CHECK(fminl(2.0L, (long double)NAN) == 2.0L && !fetestexcept(FE_INVALID));
    CHECK(fmaxf((float)NAN, 2.0f) == 2.0f && !fetestexcept(FE_INVALID));
    CHECK(fmaxf(2.0f, (float)NAN) == 2.0f && !fetestexcept(FE_INVALID));
    CHECK(fmax(NAN, 2.0) == 2.0 && !fetestexcept(FE_INVALID));
    CHECK(fmax(2.0, NAN) == 2.0 && !fetestexcept(FE_INVALID));
    CHECK(fmaxl((long double)NAN, 2.0L) == 2.0L && !fetestexcept(FE_INVALID));
    CHECK(fmaxl(2.0L, (long double)NAN) == 2.0L && !fetestexcept(FE_INVALID));
    CHECK(isnan(fmin(NAN, NAN)) && !fetestexcept(FE_INVALID));
    CHECK(isnan(fmax(NAN, NAN)) && !fetestexcept(FE_INVALID));

    /* Signed zeros in fmin/fmax (Annex F.10.9.2/F.10.9.3 ideal behavior; optional in C17) */
    CHECK(fminf(-0.0f, 0.0f) == 0.0f && fmaxf(-0.0f, 0.0f) == 0.0f);
    CHECK(fmin(-0.0, 0.0) == 0.0 && fmax(-0.0, 0.0) == 0.0);
    CHECK(fminl(-0.0L, 0.0L) == 0.0L && fmaxl(-0.0L, 0.0L) == 0.0L);
#ifdef CHECK_NPK
    CHECK(signbit(fminf(-0.0f, 0.0f)) && signbit(fminf(0.0f, -0.0f)));
    CHECK(signbit(fmin(-0.0, 0.0)) && signbit(fmin(0.0, -0.0)));
    CHECK(signbit(fminl(-0.0L, 0.0L)) && signbit(fminl(0.0L, -0.0L)));
    CHECK(!signbit(fmaxf(-0.0f, 0.0f)) && !signbit(fmaxf(0.0f, -0.0f)));
    CHECK(!signbit(fmax(-0.0, 0.0)) && !signbit(fmax(0.0, -0.0)));
    CHECK(!signbit(fmaxl(-0.0L, 0.0L)) && !signbit(fmaxl(0.0L, -0.0L)));
#endif

    /* Comparison macros must not raise FE_INVALID on NaN (C17 7.12.14) */
    volatile double nan_v = NAN, one_v = 1.0;
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);
    CHECK(!isgreater(nan_v, one_v) && !isgreaterequal(nan_v, one_v));
    CHECK(!isless(nan_v, one_v) && !islessequal(nan_v, one_v));
    CHECK(!islessgreater(nan_v, one_v) && isunordered(nan_v, one_v));
    CHECK(!fetestexcept(FE_INVALID));

    /* Annex F.10 special values */
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);
    CHECK(pow(1.0, NAN) == 1.0 && pow(NAN, 0.0) == 1.0 && pow(NAN, -0.0) == 1.0);
    CHECK(hypot(INFINITY, NAN) == INFINITY && hypot(NAN, -INFINITY) == INFINITY);
    CHECK(!fetestexcept(FE_INVALID));
    CHECK(!signbit(nextafter(-0.0, +0.0)) && signbit(nextafter(+0.0, -0.0)));
    CHECK(!signbit(nexttoward(-0.0, +0.0L)) && signbit(nexttoward(+0.0, -0.0L)));
    CHECK(isnan(nan("")) && isnan(nanf("")) && isnan(nanl("")) && !fetestexcept(FE_INVALID));

    /* Representative quiet-NaN non-signaling sweep across math families */
    CHECK_QNAN_1(fabs, double); CHECK_QNAN_1(sqrt, double); CHECK_QNAN_1(ceil, double);
    CHECK_QNAN_1(floor, double); CHECK_QNAN_1(trunc, double); CHECK_QNAN_1(round, double);
    CHECK_QNAN_1(rint, double); CHECK_QNAN_1(nearbyint, double); CHECK_QNAN_1(logb, double);
    CHECK_QNAN_1(exp, double); CHECK_QNAN_1(exp2, double); CHECK_QNAN_1(expm1, double);
    CHECK_QNAN_1(log, double); CHECK_QNAN_1(log2, double); CHECK_QNAN_1(log10, double);
    CHECK_QNAN_1(log1p, double); CHECK_QNAN_1(cbrt, double);
    CHECK_QNAN_1(sin, double); CHECK_QNAN_1(cos, double); CHECK_QNAN_1(tan, double);
    CHECK_QNAN_1(asin, double); CHECK_QNAN_1(acos, double); CHECK_QNAN_1(atan, double);
    CHECK_QNAN_1(sinh, double); CHECK_QNAN_1(cosh, double); CHECK_QNAN_1(tanh, double);
    CHECK_QNAN_1(asinh, double); CHECK_QNAN_1(acosh, double); CHECK_QNAN_1(atanh, double);
    CHECK_QNAN_1(erf, double); CHECK_QNAN_1(erfc, double);
    CHECK_QNAN_1(tgamma, double); CHECK_QNAN_1(lgamma, double);
    CHECK_QNAN_2(atan2, double); CHECK_QNAN_2(hypot, double); CHECK_QNAN_2(pow, double);
    CHECK_QNAN_2(fdim, double); CHECK_QNAN_2(fmod, double); CHECK_QNAN_2(remainder, double);
    CHECK_QNAN_2(nextafter, double);

    /* FLT_ROUNDS tracks rounding mode */
    CHECK(fesetround(FE_TONEAREST) == 0 && FLT_ROUNDS == 1);
#ifdef CHECK_NPK
    CHECK(fesetround(FE_TOWARDZERO) == 0 && FLT_ROUNDS == 0);
    CHECK(fesetround(FE_UPWARD) == 0 && FLT_ROUNDS == 2);
    CHECK(fesetround(FE_DOWNWARD) == 0 && FLT_ROUNDS == 3);
    CHECK(fesetround(0x1234) != 0 && FLT_ROUNDS == 3);
    CHECK(fesetround(FE_TONEAREST) == 0 && FLT_ROUNDS == 1);
#endif
    return 0;
}

static int check_setjmp(void) {
    /* C17 7.13 setjmp macro and longjmp */
#ifndef setjmp
#error "setjmp must be a macro per C17 7.13"
#endif
    jmp_buf jb;
    volatile int jumped = 0;
    int jv = setjmp(jb);
    if (jv == 0) {
        jumped = 1;
        longjmp(jb, 7);
    }
    CHECK(jv == 7 && jumped == 1);
    return 0;
}

static int check_misc_c17(void) {
    /* C17 7.22.3.1 (DR 460): aligned_alloc does not require size % alignment == 0 */
    void *aa1 = aligned_alloc(64, 17);
    CHECK(aa1 != NULL && ((uintptr_t)aa1 % 64) == 0);
    memset(aa1, 0xA5, 17);
    free(aa1);
    void *aa2 = aligned_alloc(4096, 100);
    CHECK(aa2 != NULL && ((uintptr_t)aa2 % 4096) == 0);
    memset(aa2, 0x5A, 100);
    free(aa2);
    /* Keep invalid-alignment calls observable under npkcee -O2 (see research/calloc.c & N39). */
    void *(*volatile alloc_aligned)(size_t, size_t) = aligned_alloc;
    errno = 0;
    CHECK(alloc_aligned(24, 64) == NULL);
#ifdef CHECK_NPK
    CHECK(errno == EINVAL);
    errno = 0;
    CHECK(alloc_aligned(0, 64) == NULL && errno == EINVAL);
#endif

    /* C17 7.11 all 24 struct lconv fields accessible */
    struct lconv *lc = localeconv();
    CHECK(lc != NULL && lc->decimal_point && strcmp(lc->decimal_point, ".") == 0);
    CHECK(lc->thousands_sep && lc->grouping && lc->int_curr_symbol && lc->currency_symbol);
    CHECK(lc->mon_decimal_point && lc->mon_thousands_sep && lc->mon_grouping);
    CHECK(lc->positive_sign && lc->negative_sign);
    (void)lc->int_frac_digits; (void)lc->frac_digits;
    (void)lc->p_cs_precedes; (void)lc->p_sep_by_space;
    (void)lc->n_cs_precedes; (void)lc->n_sep_by_space;
    (void)lc->p_sign_posn; (void)lc->n_sign_posn;
    (void)lc->int_p_cs_precedes; (void)lc->int_p_sep_by_space;
    (void)lc->int_n_cs_precedes; (void)lc->int_n_sep_by_space;
    (void)lc->int_p_sign_posn; (void)lc->int_n_sign_posn;

    CHECK(check_setjmp() == 0);

    /* C17 7.17 atomics: static initializers, enum tag, pointer scaling, addressable functions */
    CHECK(atomic_load(&g_ai) == 42);
    CHECK(kill_dependency(19) == 19);
    CHECK(!atomic_flag_test_and_set(&g_af));
    CHECK(atomic_flag_test_and_set(&g_af));
    atomic_flag_clear(&g_af);
    memory_order ord = memory_order_seq_cst;
    atomic_thread_fence(ord);
    atomic_signal_fence(ord);
    CHECK(!atomic_flag_test_and_set_explicit(&g_af, memory_order_acq_rel));
    CHECK(atomic_flag_test_and_set_explicit(&g_af, memory_order_acq_rel));
    atomic_flag_clear_explicit(&g_af, memory_order_release);
#ifdef CHECK_NPK
    /* C17 7.1.4 + 7.17.4/7.17.8: all six non-generic atomic functions are addressable in libc.a.
       (glibc omits these symbols from libc.a.) */
    void (*volatile fn_tf)(memory_order) = (atomic_thread_fence);
    void (*volatile fn_sf)(memory_order) = (atomic_signal_fence);
    bool (*volatile fn_tas)(volatile atomic_flag *) = (atomic_flag_test_and_set);
    bool (*volatile fn_tase)(volatile atomic_flag *, memory_order) = (atomic_flag_test_and_set_explicit);
    void (*volatile fn_clr)(volatile atomic_flag *) = (atomic_flag_clear);
    void (*volatile fn_clre)(volatile atomic_flag *, memory_order) = (atomic_flag_clear_explicit);
    fn_tf(ord);
    fn_sf(ord);
    CHECK(!fn_tas(&g_af));
    CHECK(fn_tase(&g_af, memory_order_acq_rel));
    fn_clre(&g_af, memory_order_release);
    CHECK(!fn_tas(&g_af));
    fn_clr(&g_af);
#endif

    atomic_int ai_arith = ATOMIC_VAR_INIT(10);
    CHECK(atomic_fetch_add(&ai_arith, 5) == 10 && atomic_load(&ai_arith) == 15);
    CHECK(atomic_fetch_sub(&ai_arith, 3) == 15 && atomic_load(&ai_arith) == 12);
#ifdef CHECK_NPK
    /* C17 7.17.7.5: atomic pointer fetch_add/sub scales by element size
       (GCC's own <stdatomic.h> adds raw bytes — GCC PR 64843). */
    int arr[4] = {10, 20, 30, 40};
    _Atomic(int *) ap = ATOMIC_VAR_INIT(arr);
    CHECK(atomic_fetch_add(&ap, 2) == arr && atomic_load(&ap) == arr + 2);
    CHECK(atomic_fetch_sub(&ap, 1) == arr + 2 && atomic_load(&ap) == arr + 1);
#endif

    /* C17 7.3 static complex initializers & 7.16 aggregate/complex varargs */
    CHECK(creal(g_cz) == 1.5 && cimag(g_cz) == -2.5);
    CHECK(crealf(g_cf) == 3.5f && cimagf(g_cf) == -4.5f);
    CHECK(creall(g_cl) == 5.5L && cimagl(g_cl) == -6.5L);
    struct SmallAgg sa = {7, 2.5};
    struct LargeAgg la = {1, 2, 3, 4, 5};
    CHECK(check_varargs(9, sa, la, CMPLX(3.0, -4.0), CMPLXF(1.5f, -2.5f), CMPLXL(5.25L, -6.75L), "end"));
#ifdef CHECK_NPK
    __npk_v4si vec = {1, 2, 3, 4};
    CHECK(check_vec_varargs(10, vec) == 20);
#endif

    /* C17 7.20 promoted INT*_C / UINT*_C types & 7.8 inttypes */
    static_assert(_Generic(INT8_C(1), int: 1, default: 0), "INT8_C promoted");
    static_assert(_Generic(UINT8_C(1), int: 1, default: 0), "UINT8_C promoted");
    static_assert(_Generic(INT64_C(1), int64_t: 1, default: 0), "INT64_C type");
    static_assert(_Generic(UINT64_C(1), uint64_t: 1, default: 0), "UINT64_C type");
    char numbuf[32];
    CHECK(snprintf(numbuf, sizeof numbuf, "%" PRId64 " %" PRIuMAX, INT64_C(-42), UINTMAX_C(99)) > 0);
    CHECK(strcmp(numbuf, "-42 99") == 0);
    /* C17 %i does not accept C23 0b/0B binary prefixes. */
    int iv = -1;
    char tail[16] = "";
    wchar_t wtail[16] = L"";
    CHECK(sscanf("0b101", "%i%15s", &iv, tail) == 2 && iv == 0 && strcmp(tail, "b101") == 0);
    iv = -1;
    CHECK(swscanf(L"0B101", L"%i%15ls", &iv, wtail) == 2 && iv == 0 && wcscmp(wtail, L"B101") == 0);

    /* C17 7.1.4 parenthesized real-function addresses */
    int (*volatile p_getc)(FILE *) = (getc);
    int (*volatile p_putc)(int, FILE *) = (putc);
    int (*volatile p_getchar)(void) = (getchar);
    int (*volatile p_putchar)(int) = (putchar);
    double (*volatile p_sin)(double) = (sin);
    double (*volatile p_fabs)(double) = (fabs);
    CHECK(p_getc && p_putc && p_getchar && p_putchar && p_sin(0.0) == 0.0 && p_fabs(-3.0) == 3.0);

    /* C17 7.27/7.28/7.29/7.30/7.4/7.14 smoke */
    struct timespec ts;
    CHECK(timespec_get(&ts, TIME_UTC) == TIME_UTC && ts.tv_sec > 0);
    mbstate_t st = {0};
    char32_t c32 = 0;
    CHECK(mbrtoc32(&c32, "A", 1, &st) == 1 && c32 == U'A');
    CHECK(isalpha('A') && iswalpha(L'A') && wcslen(L"ok") == 2);
    CHECK(signal(SIGTERM, SIG_IGN) != SIG_ERR && signal(SIGTERM, SIG_DFL) == SIG_IGN);
    CHECK(assert_disabled() && assert_enabled());
#ifdef CHECK_NPK
    CHECK(check_tgmath_after_undef_complex());
#endif
    return 0;
}

int main(void) {
    if (check_iso646_and_stdalign()) return 1;
    if (check_tmpnam_suite()) return 2;
    if (check_annex_f_math()) return 3;
    if (check_misc_c17()) return 4;
    puts("c17 conformance ok");
    finish_now(0);
}
