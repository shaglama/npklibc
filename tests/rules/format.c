/* Numbered arguments, digit grouping, exact-width lengths and allocating scans. */
#include <limits.h>
#include <locale.h>
#include <stdarg.h>
#include <stdint.h>
#include <wchar.h>
#include "check.h"

static char out[600];
static wchar_t wide[600];
static int fmt(const char *f, ...) {
    va_list ap;
    va_start(ap, f);
    errno = 0;
    memset(out, '?', sizeof out);
    int n = vsnprintf(out, sizeof out, f, ap);
    va_end(ap);
    return n;
}
static int wfmt(const wchar_t *f, ...) {
    va_list ap;
    va_start(ap, f);
    int n = vswprintf(wide, 600, f, ap);
    va_end(ap);
    return n;
}
#define SAME(text, ...) do { CHECK(fmt(__VA_ARGS__) == (int)strlen(text)); CHECK(!strcmp(out, text)); } while (0)
#define BAD(...) CHECK(fmt(__VA_ARGS__) == -1 && errno == EINVAL)

static void numbered(void) {
    SAME("x 7", "%2$s %1$d", 7, "x");
    SAME("7 7 7", "%1$d %1$d %1$d", 7);
    SAME("2.50 abc 9 1.25 -3", "%2$.2f %1$s %4$d %3$.2Lf %5$d", "abc", 2.5, 1.25L, 9, -3);
    /* Every class past the six integer and eight real registers. */
#ifndef CHECK_MUSL  /* NL_ARGMAX is 9 */
    SAME("10 9 8 7 6 5 4 3 2 1", "%10$d %9$d %8$d %7$d %6$d %5$d %4$d %3$d %2$d %1$d", 1, 2, 3, 4, 5, 6, 7, 8, 9, 10);
    SAME("a 10.5 9.5 8.5 7.5 6.5 5.5 4.5 3.5 2.5 1.5",
         "%11$s %10$.1f %9$.1f %8$.1f %7$.1f %6$.1f %5$.1f %4$.1f %3$.1f %2$.1f %1$.1f",
         1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5, 8.5, 9.5, 10.5, "a");
#endif
    /* Width and precision by number, a negative width and %%. */
    SAME("[    7] 100%", "[%1$*2$d] 100%%", 7, 5);
    SAME("[7    ]", "[%1$*2$d]", 7, -5);
    SAME("[  3.14]", "[%3$*1$.*2$f]", 6, 2, 3.14159);
    SAME("[+0042|2a]", "[%1$+05d|%1$x]", 42);
    /* Long long, pointers to text and a count. */
    int at = -1;
    SAME("abc 9223372036854775807", "%2$s%3$n %1$lld", 9223372036854775807LL, "abc", &at);
    CHECK(at == 3);
    CHECK(setlocale(LC_CTYPE, "C.UTF-8"));
    CHECK(wfmt(L"%2$ls-%1$*3$d", 5, L"w\u00e9", 3) == 6 && !wcscmp(wide, L"w\u00e9-  5"));
#ifdef CHECK_NPK
    /* Undefined in C. Diagnosed here, like gaps and mixed styles. */
    char f[20];
    snprintf(f, sizeof f, "%%%d$d", NL_ARGMAX + 1);
    BAD(f, 1);
    BAD("%2$d", 1, 2);
    BAD("%1$d %d", 1, 2);
    BAD("%d %1$d", 1, 2);
    BAD("%0$d", 1);
    BAD("%1$*d", 1, 2);
#endif
    /* A format built at run time. */
    char all[1000], want[400];
    int n = 0, w = 0;
    for (int i = 9; i >= 1; i--) n += sprintf(all + n, "%%%d$d,", i);
    for (int i = 9; i >= 1; i--) w += sprintf(want + w, "%d,", i * 11);
    CHECK(fmt(all, 11, 22, 33, 44, 55, 66, 77, 88, 99) == w && !strcmp(out, want));
}

static void grouping(void) {
    SAME("1234567", "%'d", 1234567);
    SAME("1234567.5", "%'.1f", 1234567.5);
    if (!setlocale(LC_NUMERIC, "en_US.UTF-8")) {
#ifdef CHECK_NPK
        CHECK(!"en_US.UTF-8 is built in");
#endif
        return;
    }
    if (strcmp(localeconv()->thousands_sep, ",")) return;  /* musl keeps the C values */
    SAME("0", "%'d", 0);
    SAME("999", "%'d", 999);
    SAME("1,000", "%'d", 1000);
    SAME("-1,234,567", "%'d", -1234567);
    SAME("18,446,744,073,709,551,615", "%'llu", ULLONG_MAX);
    SAME("-9,223,372,036,854,775,808", "%'lld", LLONG_MIN);
    SAME("[  12,345]", "[%'8d]", 12345);
    SAME("[12,345  ]", "[%'-8d]", 12345);
    SAME("1234567", "%d", 1234567);
    SAME("0.50", "%'.2f", 0.5);
    SAME("999.00", "%'.2f", 999.0);
    SAME("1,000.00", "%'.2f", 999.999);
    SAME("1,234,567.89", "%'.2f", 1234567.891);
    SAME("-12,345,678,901,234,567,890", "%'.0Lf", -12345678901234567890.0L);
    SAME("123,457", "%'g", 123456.7);
    SAME("1e+06", "%'g", 1e6);
    SAME("[     1,234.5]", "[%'12.1f]", 1234.5);
    SAME("1,234 x", "%2$'d %1$s", "x", 1234);
    CHECK(setlocale(LC_NUMERIC, "C"));
}

static void exact(void) {
#ifndef CHECK_MUSL
    SAME("-1 -1 -1 -1", "%w8d %w16d %w32d %w64d", 255, 65535, -1, (int64_t)-1);
    SAME("255 ffff 4294967295", "%w8u %w16x %w32u", -1, -1, -1);
    SAME("-128", "%wf8d", 128);
    SAME("-5 7", "%wf64d %w32i", (int_fast64_t)-5, 7);
    SAME("18446744073709551615", "%w64u", UINT64_MAX);
    int8_t a = 0;
    int16_t b = 0;
    int32_t c = 0;
    int64_t d = 0;
    CHECK(sscanf("-7 300 70000 5000000000", "%w8d %w16d %w32d %w64d", &a, &b, &c, &d) == 4);
    CHECK(a == -7 && b == 300 && c == 70000 && d == 5000000000);
#endif
#ifdef CHECK_NPK
    BAD("%w12d", 1);
    BAD("%wd", 1);
#endif
}

static void allocating(void) {
    char *s = 0, *t = 0;
    wchar_t *w = 0;
    int n = 0;
    CHECK(sscanf("  hello world", "%ms %m[a-z]", &s, &t) == 2);
    CHECK(!strcmp(s, "hello") && !strcmp(t, "world"));
    free(s), free(t);
    CHECK(sscanf("abcdef", "%3mc%n", &s, &n) == 1 && !memcmp(s, "abc", 3) && n == 3);
    free(s);
    CHECK(sscanf("x", "%*ms%n", &n) <= 0);
    CHECK(sscanf("12 tail", "%d %4ms", &n, &s) == 2 && n == 12 && !strcmp(s, "tail"));
    free(s);
    /* A failed conversion stores no live pointer. */
    s = (char *)1;
    CHECK(sscanf("123", "%m[a-z]", &s) == 0);
#ifdef CHECK_NPK
    CHECK(!s);
#endif
    CHECK(sscanf("wide", "%mls", &w) == 1 && !wcscmp(w, L"wide"));
    free(w);
    CHECK(swscanf(L"one two", L"%ms %mls", &s, &w) == 2 && !strcmp(s, "one") && !wcscmp(w, L"two"));
    free(s), free(w);
    /* Growth across many reallocations, from memory and from a stream. */
    size_t big = 100001;
    char *text = malloc(big + 1);
    memset(text, 'q', big);
    text[big] = 0;
    CHECK(sscanf(text, "%ms", &s) == 1 && strlen(s) == big && !strcmp(s, text));
    free(s);
    FILE *f = tmpfile();
    CHECK(f && fprintf(f, "%s %s", text, text) == (int)(2 * big + 1));
    rewind(f);
    CHECK(fscanf(f, "%ms", &s) == 1 && !strcmp(s, text));
    CHECK(fscanf(f, " %m[q]", &t) == 1 && !strcmp(t, text));
    CHECK(!fclose(f));
    free(s), free(t), free(text);
}

static void numbered_scan(void) {
    int a[9] = {0};
    char s[9] = "";
    CHECK(sscanf("1 2", "%2$d %1$d", a, a + 1) == 2 && a[0] == 2 && a[1] == 1);
    CHECK(sscanf("ab 7", "%2$s %1$d", a, s) == 2 && a[0] == 7 && !strcmp(s, "ab"));
    CHECK(sscanf("1 2 3 4 5 6 7 8 9", "%9$d %8$d %7$d %6$d %5$d %4$d %3$d %2$d %1$d", a, a + 1, a + 2, a + 3,
                 a + 4, a + 5, a + 6, a + 7, a + 8) == 9);
    for (int i = 0; i < 9; i++) CHECK(a[i] == 9 - i);
    CHECK(sscanf("12345", "%1$2d%2$d", a, a + 1) == 2 && a[0] == 12 && a[1] == 345);
    CHECK(sscanf("5 6", "%*d %1$d", a) == 1 && a[0] == 6);
    /* %n is not a conversion. Input can still fail before the first one. */
    CHECK(sscanf("", "%n%d", a, a + 1) == EOF && a[0] == 0);
    CHECK(sscanf("", "%d", a) == EOF);
#ifdef CHECK_NPK
    errno = 0;
    CHECK(sscanf("1 2", "%1$d %d", a, a + 1) == 1 && errno == EINVAL);
    CHECK(sscanf("1", "%65$d", a) == 0);
#endif
}

int main(void) {
    numbered();
    grouping();
    exact();
    allocating();
    numbered_scan();
    FINISH("format");
}
