/* Show the binary64 rounding of a decimal and its two neighbors. */
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc != 2) {
        fputs("usage: neighbors number\n", stderr);
        return 2;
    }
    char *end;
    errno = 0;
    double value = strtod(argv[1], &end);
    if (end == argv[1] || *end || errno == ERANGE || !isfinite(value)) {
        fputs("expected a finite number in range\n", stderr);
        return 1;
    }
    double below = nextafter(value, -INFINITY), above = nextafter(value, INFINITY);
    if (printf("below  %.17g  %a\nvalue  %.17g  %a\nabove  %.17g  %a\n",
               below, below, value, value, above, above) < 0) return 1;
    return fflush(stdout) != 0;
}
