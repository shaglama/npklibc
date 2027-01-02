/* C17 real functions, including fused arithmetic and quotient bits. */
#include <math.h>
#include <fenv.h>
#include <float.h>
#include <stdio.h>
#include <string.h>

#define CHECK(e) do { if (!(e)) { fprintf(stderr,"%s failed\n",#e); return __LINE__; } } while (0)
#define F(n) n##f
#define D(n) n
#define L(n) n##l
#define EDGES(fn,T,eps,huge,tiny) do { \
    int q; \
    CHECK(signbit(fn(sinh)(-0.0)) && fn(cosh)(-0.0)==1 && signbit(fn(tanh)(-0.0))); \
    CHECK(fn(sinh)(-INFINITY)==-INFINITY && fn(cosh)(-INFINITY)==INFINITY && fn(tanh)(INFINITY)==1); \
    CHECK(fn(asinh)(-INFINITY)==-INFINITY && fn(acosh)(1)==0 && isnan(fn(acosh)(-1))); \
    CHECK(signbit(fn(asinh)(-0.0)) && signbit(fn(atanh)(-0.0)) && fn(atanh)(1)==INFINITY); \
    CHECK(fn(erf)(INFINITY)==1 && fn(erfc)(INFINITY)==0 && fn(erfc)(-INFINITY)==2); \
    CHECK(signbit(fn(erf)(-0.0)) && fn(erfc)(0)==1 && isnan(fn(erf)(NAN))); \
    CHECK(fn(tgamma)(-0.0)==-INFINITY && isnan(fn(tgamma)(-2)) && fn(lgamma)(-2)==INFINITY); \
    CHECK(fn(tgamma)(5)==24 && fn(lgamma)(1)==0 && fn(lgamma)(2)==0); \
    CHECK(isnan(fn(tgamma)(-INFINITY)) && fn(lgamma)(-INFINITY)==INFINITY); \
    CHECK(fn(fma)(1+(eps),1-(eps),-1)==-(eps)*(eps)); \
    CHECK(fn(fma)(huge,2,-huge)==huge && fn(fma)(tiny,0.5,tiny)==2*(tiny)); \
    CHECK(signbit(fn(fma)(-0.0,2,-0.0)) && isnan(fn(fma)(INFINITY,0,1))); \
    CHECK(fn(remquo)(7,2,&q)==-1 && (q&7)==4); \
    CHECK(fn(remquo)(-5,2,&q)==-1 && q<0 && ((-q)&7)==2); \
    CHECK(fn(remquo)(3,-2,&q)==-1 && q<0 && ((-q)&7)==2); \
    CHECK(fn(remquo)(huge,tiny,&q)==0 && (q&7)==0); \
    CHECK(signbit(fn(remquo)(-4,2,&q)) && fn(remquo)(1,INFINITY,&q)==1); \
} while (0)
#define RUN(fn,T,n) do { \
    T x=0,y=0,z=0,r; int q=0; \
    memcpy(&x,a+3,n); memcpy(&y,a+13,n); memcpy(&z,a+23,n); \
    switch (a[0]) { \
    case 0: r=fn(sinh)(x); break; case 1: r=fn(cosh)(x); break; \
    case 2: r=fn(tanh)(x); break; case 3: r=fn(asinh)(x); break; \
    case 4: r=fn(acosh)(x); break; case 5: r=fn(atanh)(x); break; \
    case 6: r=fn(erf)(x); break; case 7: r=fn(erfc)(x); break; \
    case 8: r=fn(tgamma)(x); break; case 9: r=fn(lgamma)(x); break; \
    case 10: r=fn(fma)(x,y,z); break; case 11: r=fn(remquo)(x,y,&q); break; \
    default: return 99; } \
    CHECK(fwrite(&r,1,n,stdout)==n); \
    if (a[0]==11) CHECK(putchar((q%8)+8)!=EOF); \
} while (0)
int main(void) {
    EDGES(F,float,FLT_EPSILON,FLT_MAX,FLT_TRUE_MIN);
    EDGES(D,double,DBL_EPSILON,DBL_MAX,DBL_TRUE_MIN);
    EDGES(L,long double,LDBL_EPSILON,LDBL_MAX,LDBL_TRUE_MIN);
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(isnan(acosh(0.5)) && fetestexcept(FE_INVALID));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(atanh(-1)==-INFINITY && fetestexcept(FE_DIVBYZERO));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(isinf(tgamma(0)) && fetestexcept(FE_DIVBYZERO));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(isinf(cosh(1000)) && fetestexcept(FE_OVERFLOW));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(fma(DBL_MAX,2,-DBL_MAX)==DBL_MAX && !fetestexcept(FE_OVERFLOW));
#ifdef CHECK_NPK
    int q;
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(isnan(fma(INFINITY,0,1)) && fetestexcept(FE_INVALID));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(isnan(remquo(1,0,&q)) && fetestexcept(FE_INVALID));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(isnan(tgamma(-3)) && fetestexcept(FE_INVALID));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(isinf(lgamma(-3)) && fetestexcept(FE_DIVBYZERO));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(erfc(32)==0 && fetestexcept(FE_UNDERFLOW));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(fma(DBL_TRUE_MIN,1,0)==DBL_TRUE_MIN && !fetestexcept(FE_INEXACT|FE_UNDERFLOW));
    /* A short kernel that gives up, or never starts, leaves no flags. */
    volatile double one=1, zero=0;
    volatile float onef=1, tinyf=FLT_MIN;
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(acosh(one)==0 && lgamma(one)==0 && lgamma(2*one)==0 && tgamma(6*one)==120 && erfc(zero)==1 && sinh(zero)==0);
    CHECK(fmaf(3*onef,7*onef,-onef)==20 && fmaf(onef,onef,-onef)==0 && tgammaf(5*onef)==24 && coshf(0*onef)==1);
    CHECK(fmaf(tinyf,0.5f,tinyf)==1.5f*FLT_MIN && !fetestexcept(FE_ALL_EXCEPT));
    /* Otherwise they report an inexact result and nothing else. */
    CHECK(erf(30*one)==1 && erf(5*one)<=1 && erfc(-20*one)==2 && erfc(23*one)>0 && lgamma(1e15*one)>1e16);
    CHECK(sinh(690*one)>1e299 && tanh(39*one)==1 && atanh(0x1p-50*one)>0 && asinh(1e20*one)>46 && acosh(1e20*one)>46);
    CHECK(erff(5*onef)==1 && sinhf(20*onef)>1e8f && lgammaf(1e5f*onef)>1e6f && fetestexcept(FE_ALL_EXCEPT)==FE_INEXACT);
    /* Just below halfway. Rounding to binary64 first would lose that. */
    CHECK(fmaf(0x1.000002p-12f*onef,0x1.fffffcp-13f,0x1.000002p0f)==0x1.000002p0f);
#endif
    CHECK(!fesetround(FE_DOWNWARD) && signbit(fmal(1,2,-2)));
    unsigned char a[33];
    int modes[]={FE_TONEAREST,FE_TOWARDZERO,FE_UPWARD,FE_DOWNWARD};
    while (fread(a,1,sizeof a,stdin)==sizeof a) {
        CHECK(a[2]<4 && !fesetround(modes[a[2]]));
        if (a[1]==4) RUN(F,float,4);
        else if (a[1]==8) RUN(D,double,8);
        else RUN(L,long double,10);
        CHECK(fegetround()==modes[a[2]]);
    }
    return ferror(stdin) || fflush(stdout);
}
