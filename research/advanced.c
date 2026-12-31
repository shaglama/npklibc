/* Vary the real part and consume both components of complex results. */
#include <complex.h>
#include <math.h>
#include <unistd.h>
#include "timer.h"

static double input[256];
static volatile double observe;
#define TIME(k, expr) do { \
    double sum=0; \
    unsigned long start=now(); \
    for (unsigned long i=0; i<reps; ++i) { \
        double x=input[i & 255]; \
        sum += (expr); \
    } \
    row[k]=now()-start; \
    observe=sum; \
    if (!isfinite(sum) || sum==0) return k; \
} while (0)

static double consume(double complex z) {
    return __real__ z + 0.5*__imag__ z;
}

int main(void) {
    const unsigned long reps=8192;
    unsigned long row[21]={reps};
    int q;
    for (int i=0;i<256;++i) input[i]=0.25+i/512.0;
    TIME(1,sinh(x));
    TIME(2,cosh(x));
    TIME(3,tanh(x));
    TIME(4,asinh(x));
    TIME(5,acosh(x+1));
    TIME(6,atanh(x));
    TIME(7,erf(x));
    TIME(8,erfc(x));
    TIME(9,tgamma(x));
    TIME(10,lgamma(x));
    TIME(11,fma(x,1.125,-0.25));
    TIME(12,remquo(x,0.375,&q));
    TIME(13,cabs(CMPLX(x,0.5)));
    TIME(14,carg(CMPLX(x,0.5)));
    TIME(15,consume(csqrt(CMPLX(x,0.5))));
    TIME(16,consume(cexp(CMPLX(x,0.5))));
    TIME(17,consume(clog(CMPLX(x,0.5))));
    TIME(18,consume(cpow(CMPLX(x,0.5),CMPLX(0.75,-0.5))));
    TIME(19,consume(csin(CMPLX(x,0.5))));
    TIME(20,consume(casinh(CMPLX(x,0.5))));
    return write(1,row,sizeof row)!=sizeof row;
}
