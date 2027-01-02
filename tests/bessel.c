/* Bessel functions, the sign of log gamma and the XSI constants. */
#define _XOPEN_SOURCE 800
#include <math.h>
#include <errno.h>
#include <fenv.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#define CHECK(e) do { if (!(e)) { fprintf(stderr,"%s failed\n",#e); return __LINE__; } } while (0)
/* A call, its value, the exception flags other than inexact, and errno. */
#define CASE(call,ok,flags,code) do { \
    errno=0; CHECK(!feclearexcept(FE_ALL_EXCEPT)); \
    volatile double r=(call); int e=errno, f=fetestexcept(FE_ALL_EXCEPT & ~FE_INEXACT); \
    CHECK(ok); CHECK(f==(flags) && e==(code)); \
} while (0)

#ifdef CHECK_NPK
static int exact(void) {
    errno=0;
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(j0(0)==1 && j0(-0.0)==1 && !signbit(j1(0)) && signbit(j1(-0.0)) && !signbit(jn(2,-0.0)));
    CHECK(signbit(jn(-1,0)) && !signbit(jn(-1,-0.0)) && jn(INT_MIN,0)==0 && jn(0,0)==1);
    CHECK(j0(INFINITY)==0 && j1(-INFINITY)==0 && jn(7,INFINITY)==0);
    CHECK(y0(INFINITY)==0 && y1(INFINITY)==0 && !signbit(yn(-3,INFINITY)));
    CHECK(isnan(j0(NAN)) && isnan(jn(3,-NAN)) && isnan(y1(NAN)) && isnan(yn(0,NAN)));
    CHECK(!fetestexcept(FE_ALL_EXCEPT) && !errno);
    CASE(y0(0),r==-INFINITY,FE_DIVBYZERO,ERANGE);
    CASE(y1(-0.0),r==-INFINITY,FE_DIVBYZERO,ERANGE);
    CASE(yn(2,0),r==-INFINITY,FE_DIVBYZERO,ERANGE);
    CASE(yn(-2,0),r==-INFINITY,FE_DIVBYZERO,ERANGE);
    CASE(yn(-3,0),r==INFINITY,FE_DIVBYZERO,ERANGE);
    CASE(y0(-1),isnan(r),FE_INVALID,EDOM);
    CASE(y1(-INFINITY),isnan(r),FE_INVALID,EDOM);
    CASE(yn(4,-0x1p-1074),isnan(r),FE_INVALID,EDOM);
    CASE(y1(0x1p-1074),r==-INFINITY,FE_OVERFLOW,ERANGE);
    CASE(yn(INT_MAX,1),r==-INFINITY,FE_OVERFLOW,ERANGE);
    CASE(yn(-INT_MAX,1),r==INFINITY,FE_OVERFLOW,ERANGE);
    CASE(jn(INT_MAX,1),r==0 && !signbit(r),FE_UNDERFLOW,ERANGE);
    CASE(jn(INT_MIN,1e5),r==0 && !signbit(r),FE_UNDERFLOW,ERANGE);
    CASE(j1(-0x1p-1074),r==0 && signbit(r),FE_UNDERFLOW,ERANGE);
    CASE(j1(0x1p-1000),r==0x1p-1001,0,0);
    CASE(y0(0x1p-1074),r<-470 && r>-480,0,0);
    CHECK(!fesetround(FE_TOWARDZERO));
    CASE(j0(0x1p-300),r==0x1.fffffffffffffp-1,0,0);
    CASE(jn(INT_MAX,1),r==0,FE_UNDERFLOW,ERANGE);
    CHECK(!fesetround(FE_UPWARD));
    CASE(jn(INT_MAX,1),r==0x1p-1074,FE_UNDERFLOW,ERANGE);
    CASE(jn(-INT_MAX,1),r==0 && signbit(r),FE_UNDERFLOW,ERANGE);
    return fesetround(FE_TONEAREST);
}
static int constants(void) {
    const struct { double d; long double l, expected; } c[] = {
        {M_E,M_El,expl(1)}, {M_EGAMMA,M_EGAMMAl,0.577215664901532860606512090082402431L},
        {M_LOG2E,M_LOG2El,1/logl(2)}, {M_LOG10E,M_LOG10El,1/logl(10)},
        {M_LN2,M_LN2l,logl(2)}, {M_LN10,M_LN10l,logl(10)}, {M_PHI,M_PHIl,(1+sqrtl(5))/2},
        {M_PI,M_PIl,acosl(-1)}, {M_PI_2,M_PI_2l,acosl(0)}, {M_PI_4,M_PI_4l,atanl(1)},
        {M_1_PI,M_1_PIl,1/acosl(-1)}, {M_1_SQRTPI,M_1_SQRTPIl,1/tgammal(0.5L)},
        {M_2_PI,M_2_PIl,1/acosl(0)}, {M_2_SQRTPI,M_2_SQRTPIl,2/tgammal(0.5L)},
        {M_SQRT2,M_SQRT2l,sqrtl(2)}, {M_SQRT3,M_SQRT3l,sqrtl(3)},
        {M_SQRT1_2,M_SQRT1_2l,sqrtl(0.5L)}, {M_SQRT1_3,M_SQRT1_3l,1/sqrtl(3)},
    };
    for (unsigned i=0; i<sizeof c/sizeof *c; i++)
        CHECK(c[i].d==(double)c[i].l && fabsl(c[i].l/c[i].expected-1)<0x1p-62L);
    return 0;
}
#endif
static int signs(void) {
    /* Gamma alternates between the negative integers. */
    for (int i=0; i<40; i++) {
        signgam=0;
        CHECK(!isnan(lgamma(-i-0.5)) && signgam==(i%2 ? 1 : -1));
        signgam=0;
        CHECK(lgamma(i+0.5)>-1 && signgam==1);
#ifdef CHECK_NPK
        signgam=0;
        CHECK(!isnan(lgammaf(-i-0.25f)) && signgam==(i%2 ? 1 : -1));
        signgam=0;
        CHECK(!isnan(lgammal(-i-0x1.fp-1L)) && signgam==(i%2 ? 1 : -1));
#endif
    }
    CHECK(lgamma(-0.0)==INFINITY && signgam==-1 && lgamma(0.0)==INFINITY && signgam==1);
    signgam=7;
    CHECK(tgamma(-0.5)<0 && signgam==7);
    return 0;
}

int main(void) {
    int line;
    if ((line=signs())) return line;
#ifdef CHECK_NPK
    if ((line=exact()) || (line=constants())) return line;
#endif
    unsigned char a[14];
    int modes[]={FE_TONEAREST,FE_TOWARDZERO,FE_UPWARD,FE_DOWNWARD};
    while (fread(a,1,sizeof a,stdin)==sizeof a) {
        int n; double x, r;
        memcpy(&n,a+2,4);
        memcpy(&x,a+6,8);
        CHECK(a[1]<4 && !fesetround(modes[a[1]]));
        errno=0;
        switch (a[0]) {
        case 0: r=j0(x); break; case 1: r=j1(x); break; case 2: r=jn(n,x); break;
        case 3: r=y0(x); break; case 4: r=y1(x); break; case 5: r=yn(n,x); break;
        default: return 99;
        }
        int range=errno==ERANGE;
        CHECK(fegetround()==modes[a[1]]);
        CHECK(fwrite(&r,1,8,stdout)==8 && putchar(range)!=EOF);
    }
    return ferror(stdin) || fflush(stdout);
}
