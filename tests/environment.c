#include <fenv.h>
#include <float.h>
#include <math.h>
#include <errno.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

static int count;
static double once(void) { ++count; return -0.0; }

int main(void) {
    _Static_assert(FLT_RADIX == 2 && FLT_MANT_DIG == 24 && DBL_MANT_DIG == 53 &&
                   LDBL_MANT_DIG == 64 && LDBL_MAX_EXP == 16384, "x86 floating types");
    CHECK(fpclassify(once()) == FP_ZERO && count==1);
    CHECK(signbit(-0.0) && signbit(-0.0f) && signbit(-0.0L));
    CHECK(fpclassify(FLT_TRUE_MIN)==FP_SUBNORMAL && fpclassify(DBL_TRUE_MIN)==FP_SUBNORMAL);
    CHECK(fpclassify(LDBL_TRUE_MIN)==FP_SUBNORMAL && isnormal(LDBL_MIN));
    CHECK(isfinite(DBL_MAX) && isinf(INFINITY) && isnan(NAN) && !isnormal(0.0));
    CHECK(isunordered(3.0,NAN) && !isless(NAN,0.0) && isgreater(1.0,0.0));
    CHECK(1.0L+LDBL_EPSILON>1.0L && (double)(1.0L+LDBL_EPSILON)==1.0);
    CHECK(fegetround()==FE_TONEAREST && !feclearexcept(FE_ALL_EXCEPT));
    fenv_t saved, held;
    fexcept_t flags;
    CHECK(!fegetenv(&saved));
    CHECK(!feraiseexcept(FE_INVALID|FE_DIVBYZERO));
    CHECK(fetestexcept(FE_ALL_EXCEPT)==(FE_INVALID|FE_DIVBYZERO));
    CHECK(!fegetexceptflag(&flags,FE_ALL_EXCEPT));
    CHECK(!feholdexcept(&held) && !fetestexcept(FE_ALL_EXCEPT));
    CHECK(!feraiseexcept(FE_INEXACT) && !feupdateenv(&held));
    CHECK(fetestexcept(FE_ALL_EXCEPT)==(FE_INVALID|FE_DIVBYZERO|FE_INEXACT));
    CHECK(!feclearexcept(FE_INVALID|FE_INEXACT) && fetestexcept(FE_ALL_EXCEPT)==FE_DIVBYZERO);
    CHECK(!fesetexceptflag(&flags,FE_INVALID) && fetestexcept(FE_INVALID));
    CHECK(!fesetenv(&saved) && !fetestexcept(FE_ALL_EXCEPT));
    int modes[]={FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO};
    int positive[]={2,1,2,1},negative[]={-2,-2,-1,-1};
    for (int i=0;i<4;i++) {
        CHECK(!fesetround(modes[i]) && fegetround()==modes[i]);
        volatile double one=1.0, tiny=0x1p-54;
        volatile long double wide=1.0L, delta=0x1p-65L;
        CHECK((one+tiny>one)==(i==2));
        CHECK((wide+delta>wide)==(i==2));
        CHECK(!feclearexcept(FE_ALL_EXCEPT));
        CHECK(nearbyint(1.5)==positive[i] && nearbyintl(-1.5L)==negative[i]);
        CHECK(!fetestexcept(FE_INEXACT));
        CHECK(rintf(1.5f)==positive[i] && lrint(-1.5)==negative[i]);
        CHECK(fetestexcept(FE_INEXACT));
        CHECK(!fesetenv(&saved));
    }
    CHECK(!fesetenv(FE_DFL_ENV) && fegetround()==FE_TONEAREST);
    volatile double zero=0.0;
    volatile double inf=1.0/zero;
    CHECK(isinf(inf) && fetestexcept(FE_DIVBYZERO));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(isnan(sqrt(-1.0)) && fetestexcept(FE_INVALID));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(isnan(sqrtl(-1.0L)) && fetestexcept(FE_INVALID));
    return 0;
}
