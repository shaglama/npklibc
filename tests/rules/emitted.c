/* Functions that optimizers call on their own in hosted code. */
#include "check.h"
#include <math.h>
#include <strings.h>

#define BOTH(type, suffix, name) \
    __attribute__((noinline)) static void name(type x, type *s, type *c) { *s = sin##suffix(x); *c = cos##suffix(x); }
BOTH(float, f, bothf)
BOTH(double, , both)
BOTH(long double, l, bothl)

__attribute__((noinline)) static int differ(const void *a, const void *b, size_t n) { return memcmp(a, b, n) != 0; }

#define SAME(a, b) ((isnan(a) && isnan(b)) || ((a) == (b) && !signbit(a) == !signbit(b)))
#define TRY(type, suffix, name, x) do { \
    volatile type in = (type)(x), ws = sin##suffix(in), wc = cos##suffix(in); \
    type s = 9, c = 9; \
    sincos##suffix(in, &s, &c); \
    CHECK(SAME(s, ws) && SAME(c, wc)); \
    s = c = 9; \
    name(in, &s, &c); \
    CHECK(SAME(s, ws) && SAME(c, wc)); \
} while (0)

int main(void) {
    static const double points[] = {0, -0.0, 1e-300, -1e-20, 0.5, 0.785398163397448, 1, -2, 3.14159265358979, 22, 1e5, -1e22, 1e300,
                                    INFINITY, -INFINITY, NAN};
    for (size_t i = 0; i < sizeof(points) / sizeof(*points); i++) {
        TRY(float, f, bothf, points[i]);
        TRY(double, , both, points[i]);
        TRY(long double, l, bothl, points[i]);
    }
    /* Both results are stored after the argument was read. */
    double x = 1, other;
    sincos(x, &x, &other);
    CHECK(x == sin(1.0) && other == cos(1.0));

    char a[300], b[300];
    memset(a, 7, sizeof(a));
    memcpy(b, a, sizeof(a));
    for (size_t n = 0; n < sizeof(a); n++) {
        CHECK(!bcmp(a, b, n) && !differ(a, b, n));
        b[n] ^= 1;
        CHECK(bcmp(a, b, n + 1) && differ(a, b, n + 1) && !differ(a, b, n));
        b[n] ^= 1;
    }
    FINISH("emitted");
}
