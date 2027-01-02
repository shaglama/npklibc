#ifndef NPKLIBC_TGMATH_H
#define NPKLIBC_TGMATH_H
#include <math.h>
#include <complex.h>
#ifndef __cplusplus

/* Map integer arguments to double before combining ranks. All selector
   expressions are unevaluated. Only the selected call evaluates them.
   Use _Complex so #undef complex (C17 7.3.1p4) never breaks dispatch. */
#define __npk_rank(x) _Generic(+(x), float:0.0f, long double:0.0L, \
    float _Complex:(float _Complex)0, double _Complex:(double _Complex)0, \
    long double _Complex:(long double _Complex)0, default:0.0)
#define __npk_real(n,r) _Generic((r), float:n##f, double:n, long double:n##l)
#define __npk_both(n,c,r) _Generic((r), float:n##f, double:n, long double:n##l, \
    float _Complex:c##f, double _Complex:c, long double _Complex:c##l)
#define __npk_complex(n,r) __npk_both(n,n,r)

#define acos(x) __npk_both(acos,cacos,__npk_rank(x))((x))
#define asin(x) __npk_both(asin,casin,__npk_rank(x))((x))
#define atan(x) __npk_both(atan,catan,__npk_rank(x))((x))
#define acosh(x) __npk_both(acosh,cacosh,__npk_rank(x))((x))
#define asinh(x) __npk_both(asinh,casinh,__npk_rank(x))((x))
#define atanh(x) __npk_both(atanh,catanh,__npk_rank(x))((x))
#define cos(x) __npk_both(cos,ccos,__npk_rank(x))((x))
#define sin(x) __npk_both(sin,csin,__npk_rank(x))((x))
#define tan(x) __npk_both(tan,ctan,__npk_rank(x))((x))
#define cosh(x) __npk_both(cosh,ccosh,__npk_rank(x))((x))
#define sinh(x) __npk_both(sinh,csinh,__npk_rank(x))((x))
#define tanh(x) __npk_both(tanh,ctanh,__npk_rank(x))((x))
#define exp(x) __npk_both(exp,cexp,__npk_rank(x))((x))
#define log(x) __npk_both(log,clog,__npk_rank(x))((x))
#define sqrt(x) __npk_both(sqrt,csqrt,__npk_rank(x))((x))
#define fabs(x) __npk_both(fabs,cabs,__npk_rank(x))((x))
#define pow(x,y) __npk_both(pow,cpow,__npk_rank(x)+__npk_rank(y))((x),(y))

#define atan2(x,y) __npk_real(atan2,__npk_rank(x)+__npk_rank(y))((x),(y))
#define cbrt(x) __npk_real(cbrt,__npk_rank(x))((x))
#define ceil(x) __npk_real(ceil,__npk_rank(x))((x))
#define copysign(x,y) __npk_real(copysign,__npk_rank(x)+__npk_rank(y))((x),(y))
#define erf(x) __npk_real(erf,__npk_rank(x))((x))
#define erfc(x) __npk_real(erfc,__npk_rank(x))((x))
#define exp2(x) __npk_real(exp2,__npk_rank(x))((x))
#define expm1(x) __npk_real(expm1,__npk_rank(x))((x))
#define fdim(x,y) __npk_real(fdim,__npk_rank(x)+__npk_rank(y))((x),(y))
#define floor(x) __npk_real(floor,__npk_rank(x))((x))
#define fma(x,y,z) __npk_real(fma,__npk_rank(x)+__npk_rank(y)+__npk_rank(z))((x),(y),(z))
#define fmax(x,y) __npk_real(fmax,__npk_rank(x)+__npk_rank(y))((x),(y))
#define fmin(x,y) __npk_real(fmin,__npk_rank(x)+__npk_rank(y))((x),(y))
#define fmod(x,y) __npk_real(fmod,__npk_rank(x)+__npk_rank(y))((x),(y))
#define frexp(x,y) __npk_real(frexp,__npk_rank(x))((x),(y))
#define hypot(x,y) __npk_real(hypot,__npk_rank(x)+__npk_rank(y))((x),(y))
#define ilogb(x) __npk_real(ilogb,__npk_rank(x))((x))
#define ldexp(x,y) __npk_real(ldexp,__npk_rank(x))((x),(y))
#define lgamma(x) __npk_real(lgamma,__npk_rank(x))((x))
#define llrint(x) __npk_real(llrint,__npk_rank(x))((x))
#define llround(x) __npk_real(llround,__npk_rank(x))((x))
#define log10(x) __npk_real(log10,__npk_rank(x))((x))
#define log1p(x) __npk_real(log1p,__npk_rank(x))((x))
#define log2(x) __npk_real(log2,__npk_rank(x))((x))
#define logb(x) __npk_real(logb,__npk_rank(x))((x))
#define lrint(x) __npk_real(lrint,__npk_rank(x))((x))
#define lround(x) __npk_real(lround,__npk_rank(x))((x))
#define nearbyint(x) __npk_real(nearbyint,__npk_rank(x))((x))
#define nextafter(x,y) __npk_real(nextafter,__npk_rank(x)+__npk_rank(y))((x),(y))
#define nexttoward(x,y) __npk_real(nexttoward,__npk_rank(x))((x),(y))
#define remainder(x,y) __npk_real(remainder,__npk_rank(x)+__npk_rank(y))((x),(y))
#define remquo(x,y,z) __npk_real(remquo,__npk_rank(x)+__npk_rank(y))((x),(y),(z))
#define rint(x) __npk_real(rint,__npk_rank(x))((x))
#define round(x) __npk_real(round,__npk_rank(x))((x))
#define scalbn(x,y) __npk_real(scalbn,__npk_rank(x))((x),(y))
#define scalbln(x,y) __npk_real(scalbln,__npk_rank(x))((x),(y))
#define tgamma(x) __npk_real(tgamma,__npk_rank(x))((x))
#define trunc(x) __npk_real(trunc,__npk_rank(x))((x))
#define carg(x) __npk_complex(carg,__npk_rank(x))((x))
#define cimag(x) __npk_complex(cimag,__npk_rank(x))((x))
#define conj(x) __npk_complex(conj,__npk_rank(x))((x))
#define cproj(x) __npk_complex(cproj,__npk_rank(x))((x))
#define creal(x) __npk_complex(creal,__npk_rank(x))((x))
#endif
#endif
