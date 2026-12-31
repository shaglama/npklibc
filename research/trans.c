/* Vary the argument in every inner loop, and consume every result. */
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

int main(void) {
    const unsigned long reps=32768;
    unsigned long row[12]={reps};
    for (int i=0;i<256;++i) input[i]=0.25+i/512.0;
    TIME(1,exp(x));
    TIME(2,log(x));
    TIME(3,pow(x,1.75));
    TIME(4,cbrt(x));
    TIME(5,hypot(x,0.5));
    TIME(6,sin(x));
    TIME(7,cos(x));
    TIME(8,tan(x));
    TIME(9,atan2(x,0.5));
    TIME(10,asin(x));
    TIME(11,sin(x*0x1p900));
    return write(1,row,sizeof row)!=sizeof row;
}
