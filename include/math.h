#ifndef NPKLIBC_MATH_H
#define NPKLIBC_MATH_H
#include <bits/features.h>
__NPK_BEGIN
#if __NPK_C23
#define __STDC_VERSION_MATH_H__ 202311L
#endif
typedef float float_t;
typedef double double_t;
#define HUGE_VAL __builtin_huge_val()
#define HUGE_VALF __builtin_huge_valf()
#define HUGE_VALL __builtin_huge_vall()
#define INFINITY __builtin_inff()
#define NAN __builtin_nanf("")
#define FP_NAN 0
#define FP_INFINITE 1
#define FP_ZERO 2
#define FP_SUBNORMAL 3
#define FP_NORMAL 4
#define FP_ILOGB0 (-2147483647-1)
#define FP_ILOGBNAN (-2147483647-1)
#define MATH_ERRNO 1
#define MATH_ERREXCEPT 2
#define math_errhandling MATH_ERREXCEPT
/* Only when the compiler expands fma inline with the hardware operation. */
#ifdef __FP_FAST_FMA
#define FP_FAST_FMA 1
#endif
#ifdef __FP_FAST_FMAF
#define FP_FAST_FMAF 1
#endif
#ifdef __FP_FAST_FMAL
#define FP_FAST_FMAL 1
#endif
#define fpclassify(x) __builtin_fpclassify(FP_NAN,FP_INFINITE,FP_NORMAL,FP_SUBNORMAL,FP_ZERO,(x))
#define signbit(x) __builtin_signbit(x)
#define isfinite(x) __builtin_isfinite(x)
#define isinf(x) __builtin_isinf(x)
#define isnan(x) __builtin_isnan(x)
#define isnormal(x) __builtin_isnormal(x)
#define isgreater(x,y) __builtin_isgreater((x),(y))
#define isgreaterequal(x,y) __builtin_isgreaterequal((x),(y))
#define isless(x,y) __builtin_isless((x),(y))
#define islessequal(x,y) __builtin_islessequal((x),(y))
#define islessgreater(x,y) __builtin_islessgreater((x),(y))
#define isunordered(x,y) __builtin_isunordered((x),(y))

float fabsf(float);
float copysignf(float, float);
float sqrtf(float);
float ceilf(float);
float floorf(float);
float truncf(float);
float roundf(float);
float rintf(float);
float nearbyintf(float);
long lrintf(float);
long long llrintf(float);
long lroundf(float);
long long llroundf(float);
float modff(float, float *);
float frexpf(float, int *);
float ldexpf(float, int);
float scalbnf(float, int);
float scalblnf(float, long);
int ilogbf(float);
float logbf(float);
float nextafterf(float, float);
float nexttowardf(float, long double);
float fminf(float, float);
float fmaxf(float, float);
float fdimf(float, float);
float fmodf(float, float);
float remainderf(float, float);
float nanf(const char *);

double fabs(double);
double copysign(double, double);
double sqrt(double);
double ceil(double);
double floor(double);
double trunc(double);
double round(double);
double rint(double);
double nearbyint(double);
long lrint(double);
long long llrint(double);
long lround(double);
long long llround(double);
double modf(double, double *);
double frexp(double, int *);
double ldexp(double, int);
double scalbn(double, int);
double scalbln(double, long);
int ilogb(double);
double logb(double);
double nextafter(double, double);
double nexttoward(double, long double);
double fmin(double, double);
double fmax(double, double);
double fdim(double, double);
double fmod(double, double);
double remainder(double, double);
double nan(const char *);

long double fabsl(long double);
long double copysignl(long double, long double);
long double sqrtl(long double);
long double ceill(long double);
long double floorl(long double);
long double truncl(long double);
long double roundl(long double);
long double rintl(long double);
long double nearbyintl(long double);
long lrintl(long double);
long long llrintl(long double);
long lroundl(long double);
long long llroundl(long double);
long double modfl(long double, long double *);
long double frexpl(long double, int *);
long double ldexpl(long double, int);
long double scalbnl(long double, int);
long double scalblnl(long double, long);
int ilogbl(long double);
long double logbl(long double);
long double nextafterl(long double, long double);
long double nexttowardl(long double, long double);
long double fminl(long double, long double);
long double fmaxl(long double, long double);
long double fdiml(long double, long double);
long double fmodl(long double, long double);
long double remainderl(long double, long double);
long double nanl(const char *);

float expf(float);
float exp2f(float);
float expm1f(float);
float logf(float);
float log2f(float);
float log10f(float);
float log1pf(float);
float powf(float, float);
float cbrtf(float);
float hypotf(float, float);
float sinf(float);
float cosf(float);
float tanf(float);
float asinf(float);
float acosf(float);
float atanf(float);
float atan2f(float, float);

double exp(double);
double exp2(double);
double expm1(double);
double log(double);
double log2(double);
double log10(double);
double log1p(double);
double pow(double, double);
double cbrt(double);
double hypot(double, double);
double sin(double);
double cos(double);
double tan(double);
double asin(double);
double acos(double);
double atan(double);
double atan2(double, double);

long double expl(long double);
long double exp2l(long double);
long double expm1l(long double);
long double logl(long double);
long double log2l(long double);
long double log10l(long double);
long double log1pl(long double);
long double powl(long double, long double);
long double cbrtl(long double);
long double hypotl(long double, long double);
long double sinl(long double);
long double cosl(long double);
long double tanl(long double);
long double asinl(long double);
long double acosl(long double);
long double atanl(long double);
long double atan2l(long double, long double);

float sinhf(float);
float coshf(float);
float tanhf(float);
float asinhf(float);
float acoshf(float);
float atanhf(float);
float erff(float);
float erfcf(float);
float tgammaf(float);
float lgammaf(float);
float fmaf(float, float, float);
float remquof(float, float, int *);

double sinh(double);
double cosh(double);
double tanh(double);
double asinh(double);
double acosh(double);
double atanh(double);
double erf(double);
double erfc(double);
double tgamma(double);
double lgamma(double);
double fma(double, double, double);
double remquo(double, double, int *);

long double sinhl(long double);
long double coshl(long double);
long double tanhl(long double);
long double asinhl(long double);
long double acoshl(long double);
long double atanhl(long double);
long double erfl(long double);
long double erfcl(long double);
long double tgammal(long double);
long double lgammal(long double);
long double fmal(long double, long double, long double);
long double remquol(long double, long double, int *);

#if __NPK_DEFAULT || __NPK_HAS_XOPEN
#define M_E 2.718281828459045235360287471352662498
#define M_LOG2E 1.442695040888963407359924681001892137
#define M_LOG10E 0.4342944819032518276511289189166050823
#define M_LN2 0.6931471805599453094172321214581765681
#define M_LN10 2.302585092994045684017991454684364208
#define M_PI 3.141592653589793238462643383279502884
#define M_PI_2 1.570796326794896619231321691639751442
#define M_PI_4 0.7853981633974483096156608458198757210
#define M_1_PI 0.3183098861837906715377675267450287241
#define M_2_PI 0.6366197723675813430755350534900574481
#define M_2_SQRTPI 1.128379167095512573896158903121545172
#define M_SQRT2 1.414213562373095048801688724209698079
#define M_SQRT1_2 0.7071067811865475244008443621048490393
extern int signgam;
double j0(double);
double j1(double);
double jn(int, double);
double y0(double);
double y1(double);
double yn(int, double);
#endif
#if __NPK_GNU
void sincosf(float, float *, float *);
void sincos(double, double *, double *);
void sincosl(long double, long double *, long double *);
#endif
#if __NPK_GNU || __NPK_XOPEN(800)
#define M_EGAMMA 0.5772156649015328606065120900824024310
#define M_PHI 1.618033988749894848204586834365638118
#define M_1_SQRTPI 0.5641895835477562869480794515607725858
#define M_SQRT3 1.732050807568877293527446341505872367
#define M_SQRT1_3 0.5773502691896257645091487805019574556
#define M_El 2.718281828459045235360287471352662498L
#define M_LOG2El 1.442695040888963407359924681001892137L
#define M_LOG10El 0.4342944819032518276511289189166050823L
#define M_LN2l 0.6931471805599453094172321214581765681L
#define M_LN10l 2.302585092994045684017991454684364208L
#define M_PIl 3.141592653589793238462643383279502884L
#define M_PI_2l 1.570796326794896619231321691639751442L
#define M_PI_4l 0.7853981633974483096156608458198757210L
#define M_1_PIl 0.3183098861837906715377675267450287241L
#define M_2_PIl 0.6366197723675813430755350534900574481L
#define M_2_SQRTPIl 1.128379167095512573896158903121545172L
#define M_SQRT2l 1.414213562373095048801688724209698079L
#define M_SQRT1_2l 0.7071067811865475244008443621048490393L
#define M_EGAMMAl 0.5772156649015328606065120900824024310L
#define M_PHIl 1.618033988749894848204586834365638118L
#define M_1_SQRTPIl 0.5641895835477562869480794515607725858L
#define M_SQRT3l 1.732050807568877293527446341505872367L
#define M_SQRT1_3l 0.5773502691896257645091487805019574556L
#endif
__NPK_END
#endif
