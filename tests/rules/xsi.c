/* Random families, radix-64 text, suboptions, sized copies, terminals, collating symbols and withdrawn names. */
#include "check.h"
#include <ctype.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <pthread.h>
#include <regex.h>
#include <signal.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <wchar.h>

static void rand48(void)
{
    /* POSIX defines the generator, so every library gives these numbers. */
    unsigned short x[3] = {1, 2, 3}, seed[3] = {1, 2, 3}, all[7] = {9, 8, 7, 0xe66d, 0xdeec, 5, 13}, *old;
    srand48(-12345);
    CHECK(drand48() == 0.11632755941628048 && lrand48() == 1246873872 && mrand48() == -60550200);
    CHECK(erand48(x) == 0.44199632268870914 && nrand48(x) == 565063343 && jrand48(x) == -1485464893);
    CHECK(x[0] == 7666 && x[1] == 39619 && x[2] == 42869);
    srand48(7);
    long first = lrand48();
    old = seed48(seed);
    unsigned short kept[3] = {old[0], old[1], old[2]};
    long second = lrand48();
    seed48(kept);
    long third = lrand48();
    srand48(7);
    CHECK(lrand48() == first && lrand48() == third);
    CHECK(erand48(seed) >= 0);
    seed48((unsigned short[]){1, 2, 3});
    CHECK(lrand48() == second);
    /* lcong48 also replaces the multiplier, until the next seed. */
    lcong48(all);
    CHECK(lrand48() == 575374558 && mrand48() == -2142110544);
    srand48(7);
    CHECK(lrand48() == first);
}

static void additive(void)
{
    static _Alignas(8) char small[32], large[256];
    long a[4], b[4];
    srandom(5);
    for (int i = 0; i < 4; i++) { a[i] = random(); CHECK(a[i] >= 0 && a[i] <= 0x7fffffff); }
    srandom(5);
    for (int i = 0; i < 4; i++) { CHECK(random() == a[i]); }
#ifndef CHECK_MUSL  /* uses another generator */
    srandom(1);
    CHECK(random() == 1804289383 && random() == 846930886);
#endif
    /* Each state array continues where it stopped. */
    char *start = initstate(42, small, sizeof small);
    CHECK(start);
    for (int i = 0; i < 4; i++) { a[i] = random(); }
    CHECK(initstate(43, large, sizeof large) == small);
    for (int i = 0; i < 4; i++) { b[i] = random(); }
    CHECK(setstate(small) == large);
    long next = random();
    initstate(42, small, sizeof small);
    for (int i = 0; i < 4; i++) { CHECK(random() == a[i]); }
    CHECK(random() == next);
    initstate(43, large, sizeof large);
    for (int i = 0; i < 4; i++) { CHECK(random() == b[i]); }
    setstate(start);
    unsigned one = 9, two = 9;
    for (int i = 0; i < 100; i++) {
        int v = rand_r(&one);
        CHECK(v >= 0 && v == rand_r(&two) && one == two);
    }
}

static void text(void)
{
    CHECK(!strcmp(l64a(123456789), "JowK5") && a64l("zz/3.") == 1318911);
    CHECK(!*l64a(0) && !a64l("") && a64l("./") == 64 && (int)a64l("zzzzz1") == -1);
    for (long i = 1; i < 2000000000; i = i * 3 + 1) { CHECK(a64l(l64a(i)) == i); }

    char options[] = "ro,rw=5,foo=bar,,name=,zz", *p = options, *value;
    char *const names[] = {"ro", "rw", "name", "r", 0};
    CHECK(getsubopt(&p, names, &value) == 0 && !value);
    CHECK(getsubopt(&p, names, &value) == 1 && !strcmp(value, "5"));
    CHECK(getsubopt(&p, names, &value) == -1);
#ifndef CHECK_MUSL  /* does not return the unknown text */
    CHECK(!strcmp(value, "foo=bar"));
#endif
    CHECK(getsubopt(&p, names, &value) == -1);
    CHECK(getsubopt(&p, names, &value) == 2 && value && !*value);
    CHECK(getsubopt(&p, names, &value) == -1 && !*p);

    const char *h = "abracadabra\0abracadabrb";
    CHECK(memmem(h, 23, "dabrb", 5) == h + 18 && memmem(h, 23, "\0a", 2) == h + 11);
    CHECK(!memmem(h, 4, "abrac", 5) && memmem(h, 3, "", 0) == h && !memmem(h, 23, "xyz", 3));

    char b[8] = "ab";
    CHECK(strlcat(b, "cdefghij", 8) == 10 && !strcmp(b, "abcdefg"));
    CHECK(strlcpy(b, "xyz", 8) == 3 && !strcmp(b, "xyz"));
    CHECK(strlcpy(b, "12345678901", 8) == 11 && !strcmp(b, "1234567"));
    CHECK(strlcat(b, "zz", 3) == 5 && !strcmp(b, "1234567") && strlcpy(b, "abc", 0) == 3 && *b == '1');
    wchar_t w[6] = L"ab";
#ifndef CHECK_MUSL  /* wcslcpy and wcslcat are new in POSIX.1-2024 */
    CHECK(wcslcat(w, L"cdefg", 6) == 7 && !wcscmp(w, L"abcde"));
    CHECK(wcslcpy(w, L"q", 6) == 1 && !wcscmp(w, L"q") && wcslcpy(w, L"rst", 2) == 3 && !wcscmp(w, L"r"));
#endif
    (void)w;
}

static void storage(void)
{
    volatile size_t huge = (size_t)-1;
    errno = 0;
    CHECK(!reallocarray(0, huge / 2, 4) && errno == ENOMEM);
    char *p = reallocarray(0, 10, 10);
    CHECK(p);
    memset(p, 'x', 100);
    p = reallocarray(p, 20, 10);
    CHECK(p && p[99] == 'x');
    errno = 0;
    CHECK(!reallocarray(p, huge, 2) && errno == ENOMEM && p[0] == 'x');
    free(p);
}

static void window(void)
{
#ifdef CHECK_NPK  /* new in POSIX.1-2024 */
    struct winsize set = {.ws_row = 30, .ws_col = 90}, got;
    int f = posix_openpt(O_RDWR | O_NOCTTY);
    CHECK(f >= 0 && !tcsetwinsize(f, &set) && !tcgetwinsize(f, &got) && got.ws_row == 30 && got.ws_col == 90);
    close(f);
    CHECK(tcgetwinsize(-1, &got) == -1 && errno == EBADF);
#endif
    (void)TIOCGWINSZ;
}

/* [.x.] and [=x=] of one character mean that character (XBD 9.3.5). */
static void collating(void)
{
#ifndef CHECK_MUSL  /* does not support them */
    static const struct { const char *pattern, *yes, *no; } rows[] = {
        {"[[.a.]]", "a", ".[]="}, {"[[=a=]]", "a", ".[]="}, {"[[.-.]-0]", "-./0", "1,"}, {"[[.a.]-c]", "abc", "d-."},
        {"[a-[.c.]]", "abc", "d-."}, {"[[.].]]", "]", ".[a"}, {"[^[.a.]x]", "b.[]", "ax"}, {"[[.[.]]", "[", "]."},
        {"[[...]]", ".", "[]"}, {"[[=a=]c-d]", "acd", "b="}, {"[[.^.]a]", "^a", "b."},
    };
    for (size_t i = 0; i < sizeof rows / sizeof *rows; i++) {
        regex_t basic, extended;
        CHECK(!regcomp(&basic, rows[i].pattern, 0) && !regcomp(&extended, rows[i].pattern, REG_EXTENDED));
        for (int want = 0; want < 2; want++) {
            for (const char *p = want ? rows[i].yes : rows[i].no; *p; p++) {
                char text[] = {*p, 0};
                CHECK((fnmatch(rows[i].pattern, text, 0) == 0) == want);
                CHECK((regexec(&basic, text, 0, 0, 0) == 0) == want && (regexec(&extended, text, 0, 0, 0) == 0) == want);
            }
        }
        regfree(&basic);
        regfree(&extended);
    }
    regex_t bad;
    CHECK(regcomp(&bad, "[[.ab.]]", 0) == REG_ECOLLATE && regcomp(&bad, "[[.c.]-a]", 0) == REG_ERANGE);
#endif
}

static volatile sig_atomic_t rings;
static void ring(int signal) { (void)signal; rings++; }

static void withdrawn(void)
{
    char b[300], c[300];
    for (int i = 0; i < 300; i++) { b[i] = c[i] = (char)(i | 1); }
    for (size_t n = 0; n < 260; n += 13) {
        memcpy(b, c, sizeof b);
        bzero(b + 3, n);
        CHECK(b[2] == c[2] && b[3 + n] == c[3 + n]);
        for (size_t i = 0; i < n; i++) { CHECK(!b[3 + i]); }
        /* The source comes first, and the areas may overlap. */
        memcpy(b, c, sizeof b);
        bcopy(b, b + 7, n);
        CHECK(!memcmp(b + 7, c, n) && b[7 + n] == c[7 + n]);
        memcpy(b, c, sizeof b);
        bcopy(b + 7, b, n);
        CHECK(!memcmp(b, c + 7, n) && b[n] == c[n]);
    }
    const char *t = "a/b/c";
    CHECK(index(t, '/') == t + 1 && rindex(t, '/') == t + 3 && index(t, 0) == t + 5 && rindex(t, 0) == t + 5);
    CHECK(!index(t, 'x') && !rindex(t, 'x') && index(t, 'b' + 256) == t + 2);
    for (int i = -1; i < 512; i++) { CHECK(!!isascii(i) == (i >= 0 && i < 128)); }
    CHECK(toascii('a') == 'a' && toascii(0x1e1) == 'a' && toascii(-1) == 127);

    struct timespec from, to;
    clock_gettime(CLOCK_MONOTONIC, &from);
    CHECK(!usleep(0) && !usleep(20000) && !usleep(1100000));
    clock_gettime(CLOCK_MONOTONIC, &to);
    CHECK((to.tv_sec - from.tv_sec) * 1000000000LL + to.tv_nsec - from.tv_nsec >= 1120000000);
    signal(SIGALRM, ring);
    CHECK(ualarm(900000, 0) == 0);
    unsigned left = ualarm(5000, 5000);
    CHECK(left > 0 && left <= 900000);
    errno = 0;
    CHECK(usleep(900000) == -1 && errno == EINTR);
    while (rings < 3) { pause(); }
    left = ualarm(0, 0);
    CHECK(left <= 5000 && ualarm(0, 0) == 0);

    int status;
    pid_t child = fork();
    if (!child) { _exit(!(getpgrp() != getpid() && !setpgrp() && getpgrp() == getpid())); }
    CHECK(waitpid(child, &status, 0) == child && !status);
}

int main(void)
{
    collating();
    withdrawn();
    rand48();
    additive();
    text();
    storage();
    window();
    FINISH("xsi");
}
