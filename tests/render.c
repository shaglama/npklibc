#define _GNU_SOURCE
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

static int record(const char *fmt, ...) {
    va_list ap, cp;
    va_start(ap, fmt);
    va_copy(cp, ap);
    int n = vsnprintf(NULL, 0, fmt, cp);
    va_end(cp);
    char whole[300];
    CHECK(n >= 0 && (size_t)n < sizeof whole);
    va_copy(cp, ap);
    CHECK(vsprintf(whole, fmt, cp) == n && whole[n] == 0);
    va_end(cp);
    char *heap;
    va_copy(cp, ap);
    CHECK(vasprintf(&heap, fmt, cp) == n && !memcmp(heap, whole, n + 1));
    free(heap);
    va_end(cp);
    for (int cap = 0; cap <= n + 2; cap++) {
        char buf[304];
        memset(buf, '!', sizeof buf);
        va_copy(cp, ap);
        CHECK(vsnprintf(buf + 1, cap, fmt, cp) == n);
        va_end(cp);
        CHECK(buf[0] == '!' && buf[cap + 1] == '!');
        if (cap) {
            int m = n < cap ? n : cap - 1;
            CHECK(!memcmp(buf + 1, whole, m) && buf[m + 1] == 0);
        }
    }
    va_end(ap);
    CHECK(fwrite(whole, 1, n + 1, stdout) == (size_t)n + 1);
    return 0;
}

static int streams(FILE *file, int fd, const char *fmt, ...) {
    va_list ap, cp;
    va_start(ap, fmt);
    va_copy(cp, ap);
    int a = vfprintf(file, fmt, cp);
    va_end(cp);
    va_copy(cp, ap);
    int b = vdprintf(fd, fmt, cp);
    va_end(cp);
    int c = vprintf(fmt, ap);
    va_end(ap);
    return a == 9 && a == b && b == c;
}

int main(void) {
    CHECK(!record(""));
    CHECK(!record("%+07d|%-8.4i|% d|%+.0d|%5.0u", -3, 57, 1, 0, 0u));
    CHECK(!record("%#08x|%#X|%#o|%#.0o|%.0x|%#.5o", 11u, 65535u, 10u, 0u, 0u, 7u));
    CHECK(!record("%hhd %hhu %hd %hu %d %u %ld %lu", -128, 255, -32768, 65535,
                  INT_MIN, UINT_MAX, LONG_MIN, ULONG_MAX));
    CHECK(!record("%lld %llu %jd %ju %zu %td %" PRIx64, LLONG_MIN, ULLONG_MAX,
                  INTMAX_MIN, UINTMAX_MAX, SIZE_MAX, PTRDIFF_MIN, UINT64_MAX));
    CHECK(!record("%*.*s/%-*c/%%/%c/%s/%p", -9, 3, "abcde", 4, 0, 255, "", (void *)0x1abc));
    CHECK(!record("%*.*d|%0*.*x|%0*.*u", -9, -2, -33, 13, 7, 0x1ab, 10, -1, 51u));
    for (unsigned i = 0, x = 7; i < 256; i++, x = x * 1664525u + 1013904223u)
        CHECK(!record("%+0*d/%#.*x/%#.*o/%-*.4u", (int)(i % 27) - 13, (int)x,
                      (int)(i % 11), x, (int)(i % 13), x, (int)(i % 15), x));
    char buf[24];
    signed char a;
    short b;
    int c;
    long d;
    long long e;
    intmax_t f;
    ptrdiff_t g;
    CHECK(snprintf(buf, 3, "a%hhnb%hnc%nd%lne%llnf%jng%tn", &a, &b, &c, &d, &e, &f, &g) == 7);
    CHECK(!strcmp(buf, "ab") && a == 1 && b == 2 && c == 3 && d == 4 && e == 5 && f == 6 && g == 7);
    CHECK(sprintf(buf, "%d:%s", 77, "ok") == 5 && !strcmp(buf, "77:ok"));
    for (int n = 2047; n <= 2049; ++n) {
        char *p;
        CHECK(asprintf(&p, "a%0*d:%*s", n, 2, n, "z") == 2*n + 2);
        CHECK(p[0] == 'a' && p[1] == '0' && p[n] == '2' && p[n+1] == ':' &&
              p[2*n+1] == 'z' && !p[2*n+2]);
        free(p);
    }
    int pipefd[2];
    FILE *file = tmpfile();
    CHECK(file && !pipe(pipefd) && streams(file, pipefd[1], "%s-%05d", "cat", 6));
    CHECK(dprintf(pipefd[1], "%c", '!') == 1 && !close(pipefd[1]));
    CHECK(read(pipefd[0], buf, sizeof buf) == 10 && !memcmp(buf, "cat-00006!", 10));
    CHECK(!close(pipefd[0]));
    CHECK(fprintf(file, "%c", '!') == 1);
    rewind(file);
    CHECK(fread(buf, 1, 10, file) == 10 && !memcmp(buf, "cat-00006!", 10));
    CHECK(!fclose(file));
    CHECK(printf("%s\n", "tail") == 5);
    errno = 0;
    CHECK(dprintf(-1, "bad%d", 4) < 0 && errno == EBADF);
    return 0;
}
