/* Operations that compilers turn into calls of their support library. */
#include <complex.h>
#include <stdio.h>

static volatile unsigned __int128 a = ((unsigned __int128)1 << 100) + 7, b = 1000003;
static volatile double complex c = 1 + 2 * I, d = 3 - I;
static volatile long double complex e = 2 + I;
static volatile unsigned long bits = 0xff00ff;
static volatile double x = 1.5;
static volatile int n = 5;
static volatile __float128 quad = 1;

int main(void)
{
    unsigned __int128 quotient = a / b, rest = a % b;
    double complex product = c * d, ratio = c / d;
    long double complex square = e * e;
    printf("%lx%016lx %lu %g %g %g %g %Lg %d %d %g %g %d %g\n", (unsigned long)(quotient >> 64),
           (unsigned long)quotient, (unsigned long)rest, creal(product), cimag(product), creal(ratio), cimag(ratio),
           creall(square), __builtin_popcountl(bits), __builtin_parityl(bits), __builtin_powi(x, n), (double)a,
           (int)(unsigned __int128)x, (double)(quad + quad));
    return 0;
}
