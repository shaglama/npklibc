/* Allocation, abort and environment rules. */
#include <limits.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <sys/wait.h>
#include "check.h"

static long sys6(long n, long a, long b, long c, long d, long e) {
    long r;
    register long r10 __asm__("r10") = d, r8 __asm__("r8") = e;
    __asm__ volatile("syscall" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c), "r"(r10), "r"(r8) : "rcx", "r11", "memory");
    return r;
}
static int finish(pid_t p) {
    int st;
    CHECK(waitpid(p, &st, 0) == p);
    return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
}

/* munmap fails when splitting a mapping would exceed vm.max_map_count. */
static void refused(void) {
    pid_t c = fork();
    if (!c) {
        struct { unsigned short code; unsigned char jt, jf; unsigned k; } rule[] = {
            {0x20, 0, 0, 0},            /* load the system call number */
            {0x15, 0, 1, 11},           /* munmap */
            {0x06, 0, 0, 0x0005000c},   /* fail with ENOMEM */
            {0x06, 0, 0, 0x7fff0000},   /* allow */
        };
        struct { unsigned short n; void *rules; } filter = {4, rule};
        void *big[9], *small[600];
        for (int i = 0; i < 9; i++) memset(big[i] = malloc(2000000), i, 2000000);
        for (int i = 0; i < 600; i++) memset(small[i] = malloc(4000), i, 4000);
        if (sys6(157, 38, 1, 0, 0, 0) || sys6(157, 22, 2, (long)&filter, 0, 0)) _exit(0);  /* no seccomp */
        for (int i = 0; i < 9; i++) free(big[i]);
        for (int i = 0; i < 600; i++) free(small[i]);
        for (int i = 0; i < 9; i++) {
            if (!(big[i] = malloc(2000000))) _exit(8);
            memset(big[i], i, 2000000);
        }
        for (int i = 0; i < 9; i++) free(big[i]);
        _exit(0);
    }
    CHECK(!finish(c));
}

#ifdef CHECK_NPK
static void twice(int kind) {
    pid_t c = fork();
    if (!c) {
        close(2);
        char *a = malloc(100), *b = malloc(100), *d = malloc(100), *e = malloc(100000);
        if (!a || !b || !d || !e) _exit(9);
        if (kind == 0) { free(a); free(b); free(b); }          /* merged into a */
        if (kind == 1) { free(b); free(a); free(b); }          /* merged from a */
        if (kind == 2) { free(e); free(e); }                   /* kept mapping */
        if (kind == 3) { free(a); a = realloc(a, 200); }
        _exit(d ? 0 : 1);
    }
    CHECK(finish(c) == 125);
}
#endif

static void resized(void) {
    size_t sizes[] = {1, 40, 100, 1000, 5000, 60000, 70000, 300000, 3000000, 400, 2000000, 65536, 65537, 12, 90000, 1};
    unsigned char *p = 0;
    size_t old = 0;
    for (int round = 0; round < 3; round++)
        for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++) {
            unsigned char *q = realloc(p, sizes[i]);
            CHECK(q && !((uintptr_t)q & 15));
            size_t keep = old < sizes[i] ? old : sizes[i];
            for (size_t k = 0; k < keep; k += keep > 9999 ? 101 : 1) CHECK(q[k] == (unsigned char)(k * 7 + k / 251));
            for (size_t k = 0; k < sizes[i]; k++) q[k] = k * 7 + k / 251;
            p = q;
            old = sizes[i];
        }
    free(p);
    /* A shrunken block gives its tail back to its neighbors. */
    char *v[64];
    for (int i = 0; i < 64; i++) CHECK(v[i] = malloc(3000));
    for (int i = 0; i < 64; i++) {
        CHECK((v[i] = realloc(v[i], 100)) != 0);
        memset(v[i], i, 100);
    }
    for (int i = 0; i < 64; i += 2) free(v[i]);
    for (int i = 1; i < 64; i += 2) for (int k = 0; k < 100; k++) CHECK(v[i][k] == i);
    for (int i = 1; i < 64; i += 2) free(v[i]);
}

enum { SLOTS = 300, STEPS = 15000 };
static size_t pick(unsigned *r) {
    unsigned x = *r = *r * 1103515245u + 12345u;
    x = x >> 8 & 0x7fffff;
    return x & 7 ? x / 8 % 700 : x & 8 ? x / 16 % 20000 : x / 16 % 200000;
}
static void *churn(void *arg) {
    unsigned r = (unsigned)(uintptr_t)arg * 7919;
    struct { unsigned char *p; size_t n; unsigned char v; } s[SLOTS] = {0};
    for (int i = 0; i < STEPS + SLOTS; i++) {
        int k = i < STEPS ? (int)(pick(&r) % SLOTS) : i - STEPS;
        size_t n = pick(&r);
        if (s[k].p) {
            for (size_t j = 0; j < s[k].n; j += s[k].n > 2000 ? 97 : 1) CHECK(s[k].p[j] == s[k].v);
            if (i < STEPS && n % 3 == 0) {
                size_t m = n < s[k].n ? n : s[k].n;
                CHECK((s[k].p = realloc(s[k].p, n + 1)) != 0);
                for (size_t j = 0; j < m; j += m > 2000 ? 97 : 1) CHECK(s[k].p[j] == s[k].v);
                s[k].n = n + 1;
                memset(s[k].p, s[k].v, n + 1);
            } else {
                free(s[k].p);
                s[k].p = 0;
            }
        } else if (i < STEPS) {
            size_t align = 16u << (n % 9);
            if (n % 5 == 0) {
                s[k].p = calloc(1, n + 1);
                CHECK(s[k].p);
                for (size_t j = 0; j <= n; j += n > 2000 ? 97 : 1) CHECK(!s[k].p[j]);
            } else if (n % 5 == 1) {
                CHECK(!posix_memalign((void **)&s[k].p, align, n + 1) && !((uintptr_t)s[k].p % align));
            } else s[k].p = malloc(n + 1);
            CHECK(s[k].p);
            s[k].n = n + 1;
            s[k].v = i;
            memset(s[k].p, i, n + 1);
        }
    }
    return 0;
}

/* abort raises the signal on the calling thread. */
static sigjmp_buf back;
static pthread_t worker;
static int returned;
static void aborted(int s) {
    (void)s;
    if (pthread_equal(pthread_self(), worker)) siglongjmp(back, 1);
    _exit(7);
}
static void *aborting(void *a) {
    worker = pthread_self();
    if (!sigsetjmp(back, 1)) abort();
    returned = 1;
    return a;
}

static void environment(void) {
    char name[20], value[20];
    for (int i = 0; i < 2000; i++) {
        sprintf(name, "NPK_%d", i);
        sprintf(value, "%d", i * 3);
        CHECK(!setenv(name, value, 1));
    }
    for (int i = 0; i < 2000; i += 3) CHECK(!unsetenv((sprintf(name, "NPK_%d", i), name)));
    static char put[] = "NPK_0=put";
    CHECK(!putenv(put) && !strcmp(getenv("NPK_0"), "put"));
    for (int i = 1; i < 2000; i++) {
        sprintf(name, "NPK_%d", i);
        char *v = getenv(name);
        CHECK(i % 3 ? v && atoi(v) == i * 3 : !v);
    }
    CHECK(!clearenv() && !getenv("NPK_1") && !setenv("A", "b", 0) && !strcmp(getenv("A"), "b"));
}

int main(void) {
    volatile int low = INT_MIN;
    volatile long llow = LONG_MIN;
    CHECK(abs(low) == INT_MIN && labs(llow) == LONG_MIN && abs(-5) == 5);
    refused();
#ifdef CHECK_NPK
    for (int i = 0; i < 4; i++) twice(i);
#endif
    resized();
    churn((void *)9);
    pthread_t t[4];
    for (long i = 0; i < 4; i++) CHECK(!pthread_create(t + i, 0, churn, (void *)(i + 1)));
    for (int i = 0; i < 4; i++) CHECK(!pthread_join(t[i], 0));
    CHECK(signal(SIGABRT, aborted) != SIG_ERR);
    CHECK(!pthread_create(t, 0, aborting, 0) && !pthread_join(t[0], 0) && returned);
    environment();
    FINISH("memory");
}
