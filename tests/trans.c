/* The records contain exact input bits, independent of either libc's parser. */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <float.h>
#include <fenv.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
#define F(name) name##f
#define D(name) name
#define L(name) name##l

#define SPECIAL(fn, tiny, huge) do { \
    CHECK(fn(exp)(0)==1 && fn(exp2)(-3)==0.125 && fn(exp)(-INFINITY)==0); \
    CHECK(signbit(fn(expm1)(-0.0)) && fn(expm1)(-INFINITY)==-1); \
    CHECK(fn(log)(1)==0 && fn(log2)(0.125)==-3 && fn(log10)(100)==2); \
    CHECK(signbit(fn(log1p)(-0.0)) && fn(log1p)(tiny)==tiny); \
    CHECK(fn(pow)(NAN,0)==1 && fn(pow)(1,NAN)==1 && fn(pow)(-1,INFINITY)==1); \
    CHECK(fn(pow)(-2,3)==-8 && fn(pow)(-2,-4)==0.0625 && isnan(fn(pow)(-2,0.5))); \
    CHECK(signbit(fn(pow)(-0.0,3)) && !signbit(fn(pow)(-0.0,2))); \
    CHECK(fn(pow)(-0.0,-3)==-INFINITY && fn(pow)(-INFINITY,-2)==0); \
    CHECK(fn(pow)(0.5,INFINITY)==0 && fn(pow)(-2,-INFINITY)==0); \
    CHECK(fn(cbrt)(-8)==-2 && signbit(fn(cbrt)(-0.0))); \
    CHECK(fn(hypot)(-3,4)==5 && fn(hypot)(huge,tiny)==huge); \
    CHECK(isinf(fn(hypot)(INFINITY,NAN)) && !signbit(fn(hypot)(-0.0,-0.0))); \
    CHECK(signbit(fn(sin)(-0.0)) && signbit(fn(tan)(-0.0)) && fn(cos)(-0.0)==1); \
    CHECK(isnan(fn(sin)(INFINITY)) && isnan(fn(cos)(-INFINITY)) && isnan(fn(tan)(NAN))); \
    CHECK(signbit(fn(asin)(-0.0)) && signbit(fn(atan)(-0.0)) && fn(acos)(1)==0); \
    CHECK(isnan(fn(asin)(2)) && isnan(fn(acos)(-2))); \
    CHECK(fn(atan2)(-0.0,-0.0)<-3 && fn(atan2)(0,-0.0)>3 && signbit(fn(atan2)(-0.0,1))); \
    CHECK(fn(atan2)(INFINITY,-INFINITY)>2 && fn(atan2)(-INFINITY,INFINITY)<0); \
    CHECK(fn(atan)(INFINITY)>1.5 && fn(atan2)(1,INFINITY)==0); \
} while (0)

#define EVAL(fn) do { \
    switch (op) { \
    case 0: z=fn(exp)(x); break; case 1: z=fn(exp2)(x); break; \
    case 2: z=fn(expm1)(x); break; case 3: z=fn(log)(x); break; \
    case 4: z=fn(log2)(x); break; case 5: z=fn(log10)(x); break; \
    case 6: z=fn(log1p)(x); break; case 7: z=fn(pow)(x,y); break; \
    case 8: z=fn(cbrt)(x); break; case 9: z=fn(hypot)(x,y); break; \
    case 10: z=fn(sin)(x); break; case 11: z=fn(cos)(x); break; \
    case 12: z=fn(tan)(x); break; case 13: z=fn(asin)(x); break; \
    case 14: z=fn(acos)(x); break; case 15: z=fn(atan)(x); break; \
    case 16: z=fn(atan2)(x,y); break; default: return 98; \
    } \
} while (0)
#define RUN(T,fn,n) do { \
    T x=0,y=0,z; \
    memcpy(&x,record+3,n); memcpy(&y,record+13,n); \
    EVAL(fn); \
    CHECK(fwrite(&z,1,n,stdout)==n); \
} while (0)

int main(void) {
    SPECIAL(F, FLT_TRUE_MIN, FLT_MAX);
    SPECIAL(D, DBL_TRUE_MIN, DBL_MAX);
    SPECIAL(L, LDBL_TRUE_MIN, LDBL_MAX);
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(isnan(log(-1)) && fetestexcept(FE_INVALID));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(log1pl(-1)==-INFINITY && fetestexcept(FE_DIVBYZERO));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(isinf(expf(1000)) && fetestexcept(FE_OVERFLOW));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(exp2(-2000)==0 && fetestexcept(FE_UNDERFLOW));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(isnan(pow(-1,0.25)) && fetestexcept(FE_INVALID));
#ifdef CHECK_NPK
    /* Exact results and exception isolation, including the short kernels. */
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(atan(0x1p-410)==0x1p-410 && !fetestexcept(FE_UNDERFLOW));
    CHECK(!fetestexcept(FE_INVALID|FE_OVERFLOW|FE_DIVBYZERO));
    CHECK(!fesetround(FE_UPWARD));
    CHECK(log10(10)==1 && log10l(1000)==3);
    CHECK(!fesetround(FE_DOWNWARD));
    CHECK(pow(10,2)==100 && powl(-3,3)==-27);
    CHECK(!fesetround(FE_TONEAREST));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(exp2(-1074)==DBL_TRUE_MIN && !fetestexcept(FE_UNDERFLOW));
    CHECK(!feraiseexcept(FE_DIVBYZERO));
    CHECK(sin(0.5)>0 && fetestexcept(FE_DIVBYZERO));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(cos(DBL_MAX)<1 && !fetestexcept(FE_INVALID|FE_OVERFLOW|FE_UNDERFLOW));
#endif
    unsigned char record[23];
    int modes[]={FE_TONEAREST,FE_TOWARDZERO,FE_UPWARD,FE_DOWNWARD};
    while (fread(record,1,sizeof record,stdin)==sizeof record) {
        int op=record[0];
        CHECK(record[2]<4 && !fesetround(modes[record[2]]));
        if (record[1]==4) RUN(float,F,4);
        else if (record[1]==8) RUN(double,D,8);
        else RUN(long double,L,10);
        CHECK(fegetround()==modes[record[2]]);
    }
    return ferror(stdin) || fflush(stdout);
}
