#ifndef NPKLIBC_MATH_H
#define NPKLIBC_MATH_H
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
#endif
