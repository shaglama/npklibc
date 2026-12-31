/* Convert a point to polar coordinates without squaring huge inputs. */
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int coordinate(const char *s, double *out) {
    char *end;
    errno = 0;
    *out = strtod(s, &end);
    return end != s && !*end && errno != ERANGE && isfinite(*out);
}

int main(int argc, char **argv) {
    double x, y;
    if (argc != 3) {
        fputs("usage: polar x y\n", stderr);
        return 2;
    }
    if (!coordinate(argv[1], &x) || !coordinate(argv[2], &y) || (x == 0 && y == 0)) {
        fputs("expected a finite nonzero point\n", stderr);
        return 1;
    }
    double radius = hypot(x, y);
    if (!isfinite(radius)) {
        fputs("radius out of range\n", stderr);
        return 1;
    }
    double degrees = atan2(y, x) * (180.0 / acos(-1.0));
    if (printf("radius %.8g  angle %.8g degrees\n", radius, degrees) < 0) return 1;
    return fflush(stdout) != 0;
}
