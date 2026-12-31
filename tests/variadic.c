#include <stdarg.h>
#include <stdint.h>
#include <string.h>

_Static_assert(sizeof(va_list) == 24, "SysV argument list");
extern uint64_t probe(va_list, int, unsigned short *);

static int consume(va_list ap) {
    va_list copy;
    va_copy(copy, ap);
    int ok = 1;
    for (int i = 0; i < 10; i++) {
        int n = va_arg(copy, int);
        double d = va_arg(copy, double);
        uint64_t bits;
        memcpy(&bits, &d, sizeof bits);
        if (n != i - 5 || (int)probe(ap, 0, NULL) != n) ok = 0;
        if (d != 0.5 + i || probe(ap, 1, NULL) != bits) ok = 0;
        if (i == 5 || i == 9) {
            long double x = va_arg(copy, long double);
            unsigned short top, expected;
            memcpy(&bits, &x, sizeof bits);
            memcpy(&expected, (unsigned char *)&x + 8, 2);
            if (x != (i == 5 ? -1.25L : 7.75L) ||
                probe(ap, 2, &top) != bits || top != expected) ok = 0;
        }
    }
    char *s = va_arg(copy, char *);
    if ((char *)probe(ap, 0, NULL) != s || strcmp(s, "tail")) ok = 0;
    va_end(copy);
    return ok;
}

static int invoke(int (*callback)(va_list), ...) {
    va_list ap;
    va_start(ap, callback);
    int ok = callback(ap);
    va_end(ap);
    return ok;
}

#if __STDC_VERSION__ >= 202311L
static int unnamed(...) {
    va_list ap;
    va_start(ap);
    int n = va_arg(ap, int);
    va_end(ap);
    return n;
}
#endif

int main(void) {
#if __STDC_VERSION__ >= 202311L
    if (unnamed(37) != 37) return 2;
#endif
    return !invoke(consume, (signed char)-5, 0.5f, (short)-4, 1.5, -3, 2.5, -2, 3.5,
                   -1, 4.5, 0, 5.5, -1.25L, 1, 6.5, 2, 7.5, 3, 8.5, 4, 9.5, 7.75L, "tail");
}
