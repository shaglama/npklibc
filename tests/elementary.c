#include <float.h>
#include <math.h>
#include <fenv.h>
#include <limits.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

#define EXERCISE(T,fn,minimum,maximum,smallest,precision) do { \
    T whole; int e; \
    CHECK(fn(fabs)(-3)==3 && !signbit(fn(fabs)(-0.0))); \
    CHECK(signbit(fn(copysign)(0,-1)) && signbit(fn(sqrt)(-0.0))); \
    CHECK(fn(sqrt)(2.25)==1.5 && fn(fmod)(-9,4)==-1 && fn(remainder)(7,2)==-1); \
    CHECK(fn(fmod)(maximum,smallest)==0 && isnan(fn(fmod)(2,0))); \
    CHECK(fn(ceil)(-1.75)==-1 && fn(floor)(-1.25)==-2 && fn(trunc)(1.75)==1); \
    CHECK(fn(round)(-2.5)==-3 && fn(round)(2.5)==3 && fn(round)(smallest)==0); \
    CHECK(fn(lround)(-3.5)==-4 && fn(llround)(3.5)==4 && fn(lrint)(-1.5)==-2 && fn(llrint)(2.5)==2); \
    CHECK(fn(rint)(2.5)==2 && fn(nearbyint)(2.5)==2); \
    CHECK(signbit(fn(trunc)(-0.5)) && fn(ceil)(smallest)==1); \
    CHECK(fn(modf)(-3.25,&whole)==-0.25 && whole==-3); \
    CHECK(signbit(fn(modf)(-INFINITY,&whole)) && isinf(whole)); \
    CHECK(fn(fmin)(NAN,1)==1 && fn(fmax)(2,NAN)==2 && fn(fdim)(5,3)==2); \
    CHECK(fn(frexp)(smallest,&e)==0.5 && fn(ldexp)(0.5,e)==smallest); \
    CHECK(fn(frexp)(minimum,&e)==0.5 && fn(scalbn)(0.5,e)==minimum); \
    CHECK(fn(ilogb)(smallest)==e-precision && fn(logb)(minimum)==e-1); \
    CHECK(fn(scalbln)(minimum,1-precision)==smallest); \
    CHECK(fn(nextafter)(0,-1)==-smallest && fn(nextafter)(-smallest,1)==0); \
    CHECK(fn(nextafter)(1,2)==1+fn(ldexp)(1,1-precision)); \
    CHECK(fn(nextafter)(INFINITY,0)==maximum && isinf(fn(nextafter)(maximum,INFINITY))); \
    CHECK(signbit(fn(nextafter)(0,-0.0)) && isnan(fn(nan)(""))); \
    CHECK(fn(scalbn)(maximum,INT_MIN)==0 && isinf(fn(scalbn)(smallest,INT_MAX))); \
} while (0)
#define SINGLE(name) name##f
#define DOUBLE(name) name
#define EXTENDED(name) name##l

int main(void) {
    EXERCISE(float,SINGLE,FLT_MIN,FLT_MAX,FLT_TRUE_MIN,FLT_MANT_DIG);
    EXERCISE(double,DOUBLE,DBL_MIN,DBL_MAX,DBL_TRUE_MIN,DBL_MANT_DIG);
    EXERCISE(long double,EXTENDED,LDBL_MIN,LDBL_MAX,LDBL_TRUE_MIN,LDBL_MANT_DIG);
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(nextafterl(LDBL_MAX,LDBL_MAX)==LDBL_MAX && !fetestexcept(FE_OVERFLOW));
    CHECK(floor(DBL_MAX)==DBL_MAX && fdim(-DBL_MAX,DBL_MAX)==0 && !fetestexcept(FE_OVERFLOW));
    CHECK(ilogb(0)==FP_ILOGB0 && fetestexcept(FE_INVALID));
    CHECK(nexttoward(1.0,1.0L+LDBL_EPSILON)>1.0);
    CHECK(nexttowardf(1.0f,1.0L-LDBL_EPSILON)<1.0f);
    CHECK(nexttowardl(1.0L,1.0L+LDBL_EPSILON)>1.0L);
    CHECK(!fesetround(FE_DOWNWARD) && scalbn(DBL_MAX,1)==DBL_MAX);
    CHECK(!fesetround(FE_UPWARD) && scalbn(DBL_TRUE_MIN,-1)==DBL_TRUE_MIN);
    CHECK(!fesetround(FE_TONEAREST) && !feclearexcept(FE_ALL_EXCEPT));
    CHECK(scalbn(DBL_MIN,-1)==DBL_MIN/2 && !fetestexcept(FE_INEXACT|FE_UNDERFLOW));
    CHECK(scalbn(DBL_TRUE_MIN,-1)==0 && fetestexcept(FE_UNDERFLOW));
    return 0;
}
