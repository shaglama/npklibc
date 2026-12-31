#define _GNU_SOURCE
#include <stdio.h>
#include <fcntl.h>
#include <stdarg.h>
#include <inttypes.h>
#include <limits.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

static int parse(const char *s, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsscanf(s, fmt, ap);
    va_end(ap);
    return n;
}

static int from(FILE *f, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = f ? vfscanf(f, fmt, ap) : vscanf(fmt, ap);
    va_end(ap);
    return n;
}

int main(void) {
    int a, n = -1;
    unsigned b, c;
    char end, s[32], t[32];
    CHECK(parse("   -011 0XaB 17 123!Z", "%i%x%o %*3u%n%c", &a, &b, &c, &n, &end) == 4);
    CHECK(a == -9 && b == 171 && c == 15 && n == 19 && end == '!');
    CHECK(sscanf(" -12:ABC-XYZ]09..", "%3d:%12[]A-Z-]%2[0-9]%n", &a, s, t, &n) == 3);
    CHECK(a == -12 && !strcmp(s, "ABC-XYZ]") && !strcmp(t, "09") && n == 15);
    CHECK(sscanf("x y, \tz%!", "%3[^,],%1s%%%c", s, t, &end) == 3);
    CHECK(!strcmp(s, "x y") && !strcmp(t, "z") && end == '!');
    CHECK(sscanf("~12345", "%*c%3u%2c%n", &b, t, &n) == 2 && b == 123 && !memcmp(t, "45", 2) && n == 6);
    CHECK(sscanf("x", "%u", &b) == 0 && sscanf("42:", "%d:%u", &a, &b) == 1 && a == 42);
    CHECK(sscanf(" \n", "%d", &a) == EOF && sscanf("", "%c", &end) == EOF);
    CHECK(sscanf("x", "%n", &n) == 0 && n == 0);
    CHECK(sscanf("  alpha beta!", "%*s %4s%n%c", s, &n, &end) == 2);
    CHECK(!strcmp(s, "beta") && n == 12 && end == '!');
    signed char sc, cc;
    short sh, consumed;
    long l;
    long long ll;
    uintmax_t max;
    size_t z;
    ptrdiff_t d;
    void *p = NULL;
    CHECK(sscanf("-128 32767 -90 -9223372036854775808 18446744073709551615 78 -2 0x1abc",
                 "%hhd%hn%hd%ld%lld%ju%zu%td%p%hhn", &sc, &consumed, &sh, &l, &ll, &max, &z, &d, &p, &cc) == 8);
    CHECK(sc == -128 && consumed == 4 && sh == 32767 && l == -90 && ll == LLONG_MIN && max == UINTMAX_MAX);
    CHECK(z == 78 && d == -2 && p == (void *)0x1abc && cc == 69);
    for (uint32_t i = 0, x = 9; i < 512; i++, x = x * 1664525u + 1013904223u) {
        char buf[80];
        int count = snprintf(buf, sizeof buf, "%+d %#x %#o", (int)x, x, x);
        CHECK(sscanf(buf, "%d%x%o%n", &a, &b, &c, &n) == 3);
        CHECK(a == (int)x && b == x && c == x && n == count);
    }

    FILE *f = tmpfile();
    CHECK(f && fwrite("12xy+3!\0\377", 1, 9, f) == 9);
    rewind(f);
    CHECK(from(f, "%d%n", &a, &n) == 1 && a == 12 && n == 2 && ftell(f) == 2);
    CHECK(fscanf(f, "z%u", &b) == 0 && getc(f) == 'x');
    CHECK(fscanf(f, "%d", &a) == 0 && getc(f) == 'y');
    CHECK(fscanf(f, "%2d%3c%n", &a, s, &n) == 2 && a == 3 && n == 5);
    CHECK(s[0] == '!' && !s[1] && (unsigned char)s[2] == 255);
    CHECK(fscanf(f, "%c", &end) == EOF && feof(f) && !ferror(f));
    CHECK(!fclose(f));
    int fd[2];
    CHECK(!pipe2(fd, O_NONBLOCK) && write(fd[1], "87", 2) == 2);
    f = fdopen(fd[0], "r");
    CHECK(f && fscanf(f, "%2u", &b) == 1 && b == 87 && !feof(f));
#ifdef NPKLIBC_STDIO_H
    CHECK(!ferror(f));  /* Width exhausted, no extra nonblocking read. */
#endif
    CHECK(!close(fd[1]) && !fclose(f));
    CHECK(!pipe(fd) && write(fd[1], "cat 77", 6) == 6 && !close(fd[1]));
    CHECK(dup2(fd[0], 0) == 0 && !close(fd[0]));
    CHECK(scanf("%3s", s) == 1 && !strcmp(s, "cat"));
    CHECK(from(NULL, "%u", &b) == 1 && b == 77);
    return 0;
}
