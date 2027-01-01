#define _GNU_SOURCE
#include <alloca.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "fail %s:%d\n", __FILE__, __LINE__); return 1; } } while (0)

#ifdef NPK
struct sig_arg {
    int sig;
    char copy[64];
    pthread_barrier_t *bar;
};

static void *sig_worker(void *arg) {
    struct sig_arg *a = arg;
    char *s = strsignal(a->sig);
    pthread_barrier_wait(a->bar);
    strncpy(a->copy, s, sizeof(a->copy) - 1);
    a->copy[sizeof(a->copy) - 1] = 0;
    return NULL;
}
#endif

int main(void) {
    /* mempcpy: zero, short, and across the 2 KiB boundary */
    char src[2060], dst[2060];
    for (size_t i = 0; i < sizeof(src); i++) src[i] = (char)((i * 37 + 13) & 255);
    size_t sizes[] = {0, 1, 7, 64, 2047, 2048, 2049};
    for (size_t k = 0; k < sizeof(sizes) / sizeof(sizes[0]); k++) {
        size_t n = sizes[k];
        memset(dst, 0x5a, sizeof(dst));
        char *end = mempcpy(dst, src, n);
        CHECK(end == dst + n);
        CHECK(memcmp(dst, src, n) == 0);
        CHECK((unsigned char)dst[n] == 0x5a);
    }

    /* memccpy: guard page immediately after stopping byte */
    char *pages = mmap(NULL, 8192, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(pages != MAP_FAILED);
    CHECK(mprotect(pages + 4096, 4096, PROT_NONE) == 0);
    pages[4093] = 'a';
    pages[4094] = '\0';
    pages[4095] = (char)0xff;
    char out[128];
    memset(out, 0x42, sizeof(out));
    char *p = memccpy(out, pages + 4093, 0xff, 100);
    CHECK(p == out + 3);
    CHECK(out[0] == 'a' && out[1] == '\0' && (unsigned char)out[2] == 0xff && out[3] == 0x42);
    memset(out, 0x33, sizeof(out));
    CHECK(memccpy(out, pages + 4093, 'z', 3) == NULL);
    CHECK(out[0] == 'a' && out[1] == '\0' && (unsigned char)out[2] == 0xff && out[3] == 0x33);
    CHECK(memccpy(out, pages + 4093, 'a', 0) == NULL);
    CHECK(munmap(pages, 8192) == 0);

    /* memrchr */
    const unsigned char raw[] = {0x00, 0x80, 'x', 0xff, 'x', 0x00};
    CHECK((unsigned char *)memrchr(raw, 'x', sizeof(raw)) == raw + 4);
    CHECK((unsigned char *)memrchr(raw, 0x80, sizeof(raw)) == raw + 1);
    CHECK((unsigned char *)memrchr(raw, 0x00, sizeof(raw)) == raw + 5);
    CHECK((unsigned char *)memrchr(raw, 0x00, 3) == raw + 0);
    CHECK(memrchr(raw, 'q', sizeof(raw)) == NULL);
    CHECK(memrchr(raw, 0x00, 0) == NULL);

    /* stpcpy, stpncpy, strchrnul */
    char chain[64];
    char *c = stpcpy(chain, "alpha");
    CHECK(c == chain + 5 && *c == '\0');
    c = stpcpy(c, "-beta");
    CHECK(c == chain + 10 && strcmp(chain, "alpha-beta") == 0);
    CHECK(stpcpy(chain, "") == chain && chain[0] == '\0');

    memset(chain, 0x77, sizeof(chain));
    c = stpncpy(chain, "hi", 6);
    CHECK(c == chain + 2);
    CHECK(chain[0] == 'h' && chain[1] == 'i' && chain[2] == 0 && chain[3] == 0 &&
          chain[4] == 0 && chain[5] == 0 && chain[6] == 0x77);
    memset(chain, 0x77, sizeof(chain));
    c = stpncpy(chain, "hello", 3);
    CHECK(c == chain + 3 && memcmp(chain, "hel", 3) == 0 && chain[3] == 0x77);
    CHECK(stpncpy(chain, "hello", 0) == chain);

    const char *s = "abc\xff""def";
    CHECK(strchrnul(s, 'b') == s + 1);
    CHECK(strchrnul(s, 0xff) == s + 3);
    CHECK(strchrnul(s, '\0') == s + 7);
    CHECK(strchrnul(s, 'z') == s + 7);

    /* alloca check */
    char *stk = alloca(32);
    strcpy(stk, "stack-ok");
    CHECK(strcmp(stk, "stack-ok") == 0);

    /* ffs */
    int ffs_in[] = {0, 1, 2, 4, 6, 0x100, -1, INT_MIN, INT_MAX, 0x40000000};
    for (size_t i = 0; i < sizeof(ffs_in) / sizeof(ffs_in[0]); i++) {
        printf("ffs(%d)=%d\n", ffs_in[i], ffs(ffs_in[i]));
    }

    /* strsignal common POSIX signals (musl differs on 8 and 17 wording) */
    int common_sigs[] = {SIGHUP, SIGINT, SIGQUIT, SIGILL, SIGTRAP, SIGABRT, SIGBUS,
                         SIGKILL, SIGUSR1, SIGSEGV, SIGUSR2, SIGPIPE, SIGALRM, SIGTERM,
                         SIGCONT, SIGSTOP, SIGTSTP, SIGTTIN, SIGTTOU, SIGURG,
                         SIGXCPU, SIGXFSZ, SIGVTALRM, SIGPROF, SIGWINCH, SIGIO, SIGPWR, SIGSYS};
    for (size_t i = 0; i < sizeof(common_sigs) / sizeof(common_sigs[0]); i++) {
        printf("sig %d=%s\n", common_sigs[i], strsignal(common_sigs[i]));
    }

#ifdef NPK
    CHECK(strcmp(strsignal(SIGFPE), "Floating point exception") == 0);
    CHECK(strcmp(strsignal(SIGCHLD), "Child exited") == 0);
    CHECK(strcmp(strsignal(0), "Unknown signal 0") == 0);
    CHECK(strcmp(strsignal(-7), "Unknown signal -7") == 0);
    CHECK(strcmp(strsignal(34), "Real-time signal 0") == 0);
    CHECK(strcmp(strsignal(64), "Real-time signal 30") == 0);
    CHECK(strcmp(strsignal(65), "Unknown signal 65") == 0);

    /* Verify thread-local isolation of unknown strsignal strings */
    pthread_barrier_t bar;
    CHECK(pthread_barrier_init(&bar, NULL, 2) == 0);
    struct sig_arg a1 = {91, "", &bar}, a2 = {92, "", &bar};
    pthread_t t1, t2;
    CHECK(pthread_create(&t1, NULL, sig_worker, &a1) == 0);
    CHECK(pthread_create(&t2, NULL, sig_worker, &a2) == 0);
    CHECK(pthread_join(t1, NULL) == 0 && pthread_join(t2, NULL) == 0);
    CHECK(pthread_barrier_destroy(&bar) == 0);
    CHECK(strcmp(a1.copy, "Unknown signal 91") == 0);
    CHECK(strcmp(a2.copy, "Unknown signal 92") == 0);
#endif

    /* psignal captures stderr through a pipe and preserves errno */
    int pfd[2];
    CHECK(pipe(pfd) == 0);
    int saved_err = dup(2);
    CHECK(saved_err >= 0);
    fflush(stderr);
    CHECK(dup2(pfd[1], 2) == 2);
    close(pfd[1]);
    errno = EXDEV;
    psignal(SIGTERM, "job");
    CHECK(errno == EXDEV);
    psignal(SIGKILL, NULL);
    CHECK(errno == EXDEV);
#ifndef MUSL
    /* POSIX omits ": " for empty message; musl 1.2.5 prints ": Interrupt\n". */
    psignal(SIGINT, "");
    CHECK(errno == EXDEV);
#endif
    fflush(stderr);
    CHECK(dup2(saved_err, 2) == 2);
    close(saved_err);
    char pbuf[128];
    ssize_t got = read(pfd[0], pbuf, sizeof(pbuf) - 1);
    close(pfd[0]);
    CHECK(got > 0);
    pbuf[got] = 0;
#ifndef MUSL
    CHECK(strcmp(pbuf, "job: Terminated\nKilled\nInterrupt\n") == 0);
    printf("psignal:job: Terminated\nKilled\n");
#else
    printf("psignal:%s", pbuf);
#endif
    return 0;
}
