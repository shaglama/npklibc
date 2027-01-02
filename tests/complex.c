/* Pack the two components separately, preserving signed zeros. */
#include <complex.h>
#include <math.h>
#include <float.h>
#include <fenv.h>
#include <stdio.h>
#include <string.h>
#define CHECK(e) do { if (!(e)) { fprintf(stderr,"%s failed\n",#e); return __LINE__; } } while (0)
#define F(n) n##f
#define D(n) n
#define L(n) n##l
#ifdef CHECK_NPK
#define PROFILE(e) CHECK(e)
#else
/* These cases differ across the reference implementations. The MPC
   comparison records each reference response separately. */
#define PROFILE(e) ((void)(e))
#endif
#define EDGES(fn,T,make,huge,tiny) do { \
    T complex z=make(-4,-0.0); \
    CHECK(fn(creal)(z)==-4 && signbit(fn(cimag)(z)) && !signbit(fn(cimag)(fn(conj)(z)))); \
    CHECK(fn(carg)(z)<-3 && fn(cabs)(make(3,4))==5); \
    T complex w=fn(csqrt)(z); \
    CHECK(fn(creal)(w)==0 && !signbit(fn(creal)(w)) && fn(cimag)(w)==-2); \
    w=fn(csqrt)(make(huge,huge)); PROFILE(isfinite(fn(creal)(w)) && fn(cimag)(w)>0); \
    w=fn(csqrt)(make(tiny,tiny)); PROFILE(fn(creal)(w)>0 && fn(cimag)(w)>0); \
    w=fn(cproj)(make(-INFINITY,-1)); CHECK(fn(creal)(w)==INFINITY && fn(cimag)(w)==0 && signbit(fn(cimag)(w))); \
    w=fn(clog)(make(-1,-0.0)); CHECK(fn(creal)(w)==0 && fn(cimag)(w)<-3); \
    w=fn(cexp)(make(-INFINITY,-0.0)); CHECK(fn(creal)(w)==0 && signbit(fn(cimag)(w))); \
    w=fn(cexp)(make(0,-0.0)); CHECK(fn(creal)(w)==1 && signbit(fn(cimag)(w))); \
    w=fn(csqrt)(make(NAN,-INFINITY)); CHECK(fn(creal)(w)==INFINITY && fn(cimag)(w)==-INFINITY); \
    w=fn(ctanh)(make(-INFINITY,1)); CHECK(fn(creal)(w)==-1 && fn(cimag)(w)==0); \
    w=fn(ctan)(make(1,-INFINITY)); CHECK(fn(creal)(w)==0 && fn(cimag)(w)==-1); \
    w=fn(casinh)(make(-0.0,2)); CHECK(fn(creal)(w)<0 && fn(cimag)(w)>1.5); \
    w=fn(cacosh)(make(-2,-0.0)); CHECK(fn(creal)(w)>1 && fn(cimag)(w)<-3); \
    w=fn(casin)(make(2,-0.0)); CHECK(fn(creal)(w)>1.5 && fn(cimag)(w)<0); \
    w=fn(cacos)(make(2,-0.0)); CHECK(fn(creal)(w)==0 && fn(cimag)(w)>0); \
    w=fn(catanh)(make(2,-0.0)); PROFILE(fn(creal)(w)>0 && fn(cimag)(w)<-1.5); \
    w=fn(catan)(make(-0.0,2)); PROFILE(fn(creal)(w)<-1.5 && fn(cimag)(w)>0); \
    w=fn(cpow)(make(2,1),make(2,0)); CHECK(fn(creal)(w)>2.99 && fn(creal)(w)<3.01 && fn(cimag)(w)>3.99); \
} while (0)
#define RUN(fn,T,make,n) do { \
    T x=0,y=0,u=0,v=0; \
    memcpy(&x,a+2,n); memcpy(&y,a+12,n); memcpy(&u,a+22,n); memcpy(&v,a+32,n); \
    T complex z=make(x,y),w; \
    switch (a[0]) { \
    case 0: w=fn(cabs)(z); break; \
    case 1: w=fn(carg)(z); break; \
    case 2: w=fn(creal)(z); break; \
    case 3: w=fn(cimag)(z); break; \
    case 4: w=fn(conj)(z); break; \
    case 5: w=fn(cproj)(z); break; \
    case 6: w=fn(csqrt)(z); break; \
    case 7: w=fn(cexp)(z); break; \
    case 8: w=fn(clog)(z); break; \
    case 9: w=fn(cpow)(z,make(u,v)); break; \
    case 10: w=fn(csin)(z); break; \
    case 11: w=fn(ccos)(z); break; \
    case 12: w=fn(ctan)(z); break; \
    case 13: w=fn(csinh)(z); break; \
    case 14: w=fn(ccosh)(z); break; \
    case 15: w=fn(ctanh)(z); break; \
    case 16: w=fn(casin)(z); break; \
    case 17: w=fn(cacos)(z); break; \
    case 18: w=fn(catan)(z); break; \
    case 19: w=fn(casinh)(z); break; \
    case 20: w=fn(cacosh)(z); break; \
    case 21: w=fn(catanh)(z); break; \
    default: return 99; } \
    T r=fn(creal)(w),s=fn(cimag)(w); \
    CHECK(fwrite(&r,1,n,stdout)==n && fwrite(&s,1,n,stdout)==n); \
} while (0)
int main(void) {
    EDGES(F,float,CMPLXF,FLT_MAX,FLT_TRUE_MIN);
    EDGES(D,double,CMPLX,DBL_MAX,DBL_TRUE_MIN);
    EDGES(L,long double,CMPLXL,LDBL_MAX,LDBL_TRUE_MIN);
#ifdef CHECK_NPK
    /* Exact roots raise nothing, even where the sum of squares rounds. */
    volatile double one=1, x=-0x1.8615af545dcp+22, y=-0x1.87d1d448184p+26;
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    double complex v=csqrt(CMPLX(-3*one,4));
    CHECK(creal(v)==1 && cimag(v)==2);
    v=csqrt(CMPLX(x,y));
    CHECK(creal(v)==0x1.b22f74p+12 && cimag(v)==-0x1.ce0aap+12);
    v=clog(CMPLX(one,0));
    CHECK(creal(v)==0 && cimag(v)==0 && !fetestexcept(FE_ALL_EXCEPT));
    v=clog(CMPLX(0.6*one,-0.8));
    CHECK(fabs(creal(v))<1e-16 && creal(csqrt(CMPLX(one,2)))>1 && fetestexcept(FE_ALL_EXCEPT)==FE_INEXACT);
    v=cproj(CMPLX(-1,-INFINITY));
    CHECK(creal(v)==INFINITY && cimag(v)==0 && signbit(cimag(v)));
    v=cexp(CMPLX(INFINITY,-0.0));
    CHECK(creal(v)==INFINITY && cimag(v)==0 && signbit(cimag(v)));
    v=ccos(CMPLX(0,INFINITY));
    CHECK(creal(v)==INFINITY && cimag(v)==0 && signbit(cimag(v)));
    v=casin(CMPLX(INFINITY,-INFINITY));
    CHECK(creal(v)>0.78 && creal(v)<0.79 && cimag(v)==-INFINITY);
    v=cacosh(CMPLX(-INFINITY,-0.0));
    CHECK(creal(v)==INFINITY && cimag(v)<-3);
    v=cacosh(CMPLX(0,NAN));
    CHECK(isnan(creal(v)) && fabs(cimag(v))==acos(0));
    v=cacosh(CMPLX(1,NAN));
    CHECK(isnan(creal(v)) && isnan(cimag(v)));
    v=csqrt(CMPLX(-INFINITY,NAN));
    CHECK(isnan(creal(v)) && isinf(cimag(v)));
    v=cpow(CMPLX(2,1),CMPLX(2,0));
    CHECK(creal(v)==3 && cimag(v)==4);
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(creal(clog(CMPLX(0,-0.0)))==-INFINITY && fetestexcept(FE_DIVBYZERO));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(creal(catanh(CMPLX(1,0)))==INFINITY && fetestexcept(FE_DIVBYZERO));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(isnan(creal(csin(CMPLX(INFINITY,0)))) && fetestexcept(FE_INVALID));
#endif
    unsigned char a[42];
    while (fread(a,1,sizeof a,stdin)==sizeof a) {
        if (a[1]==4) RUN(F,float,CMPLXF,4);
        else if (a[1]==8) RUN(D,double,CMPLX,8);
        else RUN(L,long double,CMPLXL,10);
    }
    return ferror(stdin) || fflush(stdout);
}
