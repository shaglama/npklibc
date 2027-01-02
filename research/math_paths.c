// CPU time of one call, in ns, on 256 random operands per range. Prints
// function,range,ns. Define NO_BESSEL for a library without them.
#define _GNU_SOURCE
#include <complex.h>
#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <time.h>

static volatile double sink;
static double x[256], y[256];
static float xf[256], yf[256];
static const char *range;

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
    return t.tv_sec*1e9+t.tv_nsec;
}

static double uniform(void) {
    static unsigned s = 1;
    s = s*1103515245u+12345;
    return (s>>8&0xffff)/65536.0;
}

// First argument between a and b, second between 0.1 and 3.
static void fill(const char *name, double a, double b) {
    range = name;
    for (int i = 0; i < 256; i++) {
        xf[i] = x[i] = a+(b-a)*uniform();
        yf[i] = y[i] = 0.1+2.9*uniform();
    }
}

// Best of five batches of at least a millisecond.
#define TIME(name, call) do { \
    double best = 1e18; \
    for (int trial = 0; trial < 5; trial++) { \
        double start = now(), total = 0; \
        int calls = 0; \
        do { \
            for (int i = 0; i < 256; i++) total += (double)(call); \
            calls += 256; \
        } while (now()-start < 1e6); \
        double each = (now()-start)/calls; \
        if (each < best) best = each; \
        sink = total; \
    } \
    printf("%s,%s,%.1f\n", name, range, best); \
} while (0)
#define D1(f) TIME(#f, f(x[i]))
#define D2(f) TIME(#f, f(x[i],y[i]))
#define F1(f) TIME(#f, f(xf[i]))
#define F2(f) TIME(#f, f(xf[i],yf[i]))
#define C1(f) TIME(#f, creal(f(CMPLX(x[i],y[i]))))

int main(void) {
    double whole;
    int q;
    fill("-0.7..0.7", -0.7, 0.7);
    D1(sin); D1(expm1); D1(log1p); D1(sinh); D1(erf);
    F1(sinf); F1(asinf); F1(acosf); F1(atanf); F2(atan2f); F1(tanhf);
    TIME("fma", fma(x[i],y[i],x[i])); TIME("fmaf", fmaf(xf[i],yf[i],xf[i]));
    fill("0.8..100", 0.8, 100);
    D1(sin); D1(cos); D1(tan); D1(log); D1(log2); D1(log10); D1(log1p); D2(pow);
    TIME("pow y+20", pow(x[i],y[i]+20)); D1(lgamma); D1(tgamma);
    F1(sinf); F1(cosf); F1(tanf); F1(logf); F1(log2f); F1(log10f); F2(powf); F1(cbrtf); F2(hypotf);
    C1(csqrt); D1(rint); D1(lrint); D1(nearbyint); D2(fmod); TIME("modf", modf(x[i],&whole));
    TIME("remquo", remquo(x[i],y[i],&q)); TIME("feraiseexcept", feraiseexcept(FE_INEXACT));
    fill("-10..10", -10, 10);
    D1(exp); D1(expm1); D1(sinh); D1(cosh); D1(tanh); D1(asinh); D1(erf); D1(erfc);
    F1(expf); F1(exp2f); C1(cexp); C1(csin); C1(clog); C1(casinh);
    fill("1e300..9e307", 1e300, 9e307);
    D1(sin);
#ifndef NO_BESSEL
    fill("0..60", 0.1, 60);
    D1(j0); D1(y0); TIME("jn(5)", jn(5,x[i]));
    fill("64..1000", 64, 1000);
    D1(j0); D1(y1); TIME("yn(20)", yn(20,x[i]));
#endif
}
