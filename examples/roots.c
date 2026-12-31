/* Both square roots of x + iy, with the principal value first.
   The complex operand selects csqrt through the type-generic macro. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <tgmath.h>

static int coordinate(const char *s, double *out) {
    char *end;
    errno = 0;
    *out = strtod(s, &end);
    return end != s && !*end && errno != ERANGE && isfinite(*out);
}

int main(int argc, char **argv) {
    double x, y;
    if (argc != 3) {
        fputs("usage: roots x y\n", stderr);
        return 2;
    }
    if (!coordinate(argv[1], &x) || !coordinate(argv[2], &y)) {
        fputs("expected finite coordinates\n", stderr);
        return 1;
    }
    double complex root = sqrt(CMPLX(x, y));
    double a = creal(root), b = cimag(root);
    if (printf("%.9g%+.9gi\n%.9g%+.9gi\n", a, b, -a, -b) < 0) return 1;
    return fflush(stdout) != 0;
}
