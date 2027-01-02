/* The records contain exact input bits, independent of either libc's parser. */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <float.h>
#include <fenv.h>
#include <errno.h>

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

#ifdef CHECK_NPK
#define DOMAIN(e) do { \
    errno=0; feclearexcept(FE_ALL_EXCEPT); \
    CHECK(isnan(e) && errno==EDOM && fetestexcept(FE_ALL_EXCEPT)==FE_INVALID); \
} while (0)
#define CLEAN(e) do { \
    errno=0; feclearexcept(FE_ALL_EXCEPT); \
    CHECK((e) && !errno && !fetestexcept(FE_ALL_EXCEPT)); \
} while (0)
#define INEXACT(e) do { \
    errno=0; feclearexcept(FE_ALL_EXCEPT); \
    CHECK((e) && !errno && fetestexcept(FE_ALL_EXCEPT)==FE_INEXACT); \
} while (0)
#define TINY(e) do { \
    errno=0; feclearexcept(FE_ALL_EXCEPT); \
    CHECK((e) && errno==ERANGE && fetestexcept(FE_ALL_EXCEPT)==(FE_INEXACT|FE_UNDERFLOW)); \
} while (0)
#define HARDWARE(fn) do { \
    volatile long double none=0, one=1, inf=INFINITY, nan=NAN; \
    DOMAIN(fn(sqrt)(-one)); DOMAIN(fn(sqrt)(-inf)); DOMAIN(fn(fmod)(one,none)); DOMAIN(fn(fmod)(inf,one)); \
    DOMAIN(fn(remainder)(one,none)); DOMAIN(fn(remainder)(-inf,one)); \
    CLEAN(isnan(fn(sqrt)(nan)) && signbit(fn(sqrt)(-none)) && fn(sqrt)(inf)==inf && fn(sqrt)(9*one)==3); \
    CLEAN(isnan(fn(fmod)(nan,none)) && isnan(fn(fmod)(inf,nan)) && fn(fmod)(7*one,-4*one)==3); \
    CLEAN(isnan(fn(remainder)(one,nan)) && fn(remainder)(7*one,4*one)==-1 && fn(fmod)(one,inf)==1); \
} while (0)

static int boundaries(void) {
    int modes[]={FE_TONEAREST,FE_TOWARDZERO,FE_UPWARD,FE_DOWNWARD};
    HARDWARE(F); HARDWARE(D); HARDWARE(L);
    /* An exact length is not an inexact or subnormal result. */
    volatile float a=0xep-150f, b=0xcp-148f;
    volatile double c=5, d=-12;
    for (int i=0; i<4; i++) {
        CHECK(!fesetround(modes[i]));
        CLEAN(hypotf(a,b)==0x19p-149f && hypot(c,d)==13 && hypotl(c,d)==13 && hypot(c*0x1p-1074,d*0x1p-1074)==13*0x1p-1074);
    }
    CHECK(!fesetround(FE_TONEAREST));
    /* A short kernel that gives up must leave no flags behind. */
    volatile float one=1, three=3, eight=8, big=-0x1.4628acp+21f, near=0x1.004598p+0f;
    volatile double two=2, ten=10, kilo=1000;
    CLEAN(logf(one)==0 && log2f(eight)==3 && log10f(10*one)==1 && cbrtf(27*one)==3 && hypotf(three,4*one)==5);
    CLEAN(powf(three,5*one)==243 && exp2f(-three)==0.125f && expf(0*one)==1 && asinf(0*one)==0 && acosf(one)==0);
    CLEAN(sinhf(0*one)==0 && coshf(0*one)==1 && acoshf(one)==0 && erff(0*one)==0 && fmaf(three,eight,one)==25);
    CLEAN(log2(0.125*two)==-2 && log2(two*0x1p1000)==1001 && log10(kilo)==3 && log10(1e22*one)==22 && log1p(0*two)==0);
    CLEAN(pow(three,20)==3486784401 && pow(two,-30)==0x1p-30 && pow(1.5*one,11)==0x1.59fd8p+6);
    INEXACT(sinf(three)!=0 && cosf(ten)!=0 && tanf(three)!=0 && logf(three)>1 && powf(three,0.3f)>1);
    INEXACT(sin(ten)!=0 && cos(kilo)!=0 && tan(two)<-2 && log2(ten)>3 && log10(two)>0 && log1p(two)>1 && expm1(two)>6);
    INEXACT(pow(two,kilo/3)>0 && pow(ten,-kilo/5)>0 && expm1(-50*one)==-1 && log1p(0x1p-60*two)>0);
    TINY(powf(near,big)==0);
    TINY(expf(-100*one)<FLT_MIN);
    TINY(pow(two,-1100)==0);
    /* These results are normal, whatever the last correction was. */
    for (double x=-600; x>-708.3; x-=0x1.9p-5) {
        errno=0; feclearexcept(FE_ALL_EXCEPT);
        CHECK(exp(x)>=DBL_MIN && fetestexcept(FE_ALL_EXCEPT)==FE_INEXACT && !errno);
    }
    feclearexcept(FE_ALL_EXCEPT);
    CHECK(exp(-0xa.ea456a662092p+6)>0 && !fetestexcept(FE_UNDERFLOW));
    /* The x87 unit rejects these encodings as invalid operands. */
    const unsigned char bad[][10]={{1,0,0,0,0,0,0,0,0x10,0x40},{0,0,0,0,0,0,0,0,0xff,0xbf},{255,255,255,255,255,255,255,127,0xff,0x7f}};
    for (int i=0; i<3; i++) {
        long double z=0;
        memcpy(&z,bad[i],10);
        long double v[]={expl(z),logl(z),log1pl(z),powl(z,2),powl(3,z),cbrtl(z),hypotl(z,1),sinl(z),tanl(z),asinl(z),atanl(z),
                         atan2l(z,1),atan2l(1,z),sinhl(z),acoshl(z),atanhl(z),erfcl(z),tgammal(z),lgammal(z),fmal(z,1,1),rintl(z)};
        for (unsigned k=0; k<sizeof v/sizeof *v; k++) CHECK(isnan(v[k]));
        CHECK(!feclearexcept(FE_ALL_EXCEPT));
        CHECK(isnan(acoshl(z)) && fetestexcept(FE_INVALID));
    }
    return 0;
}
#endif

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
    int line=boundaries();
    if (line) return line;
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
