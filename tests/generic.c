#include <tgmath.h>
#include <complex.h>
#include <math.h>
#include <tgmath.h>
#define TYPE(expr,T) _Static_assert(_Generic((expr), T:1, default:0),#expr)
TYPE(sin(0),double);
TYPE(exp(0.0f),float);
TYPE(cos(1.0L),long double);
TYPE(sqrt(I),float complex);
TYPE(sqrt(-1.0),double);
TYPE(atanh(1.0L+I),long double complex);
TYPE(pow(2,1.0f),double);
TYPE(pow(1.0f,1.0f),float);
TYPE(pow(1,I),double complex);
TYPE(pow(I,1.0L),long double complex);
TYPE(fabs(1.0L+I),long double);
TYPE(carg(1.0f),float);
TYPE(conj(1),double complex);
TYPE(fma(1.0f,2,3.0f),double);
TYPE(fma(1.0f,2.0f,3.0L),long double);
TYPE(ldexp(1.0f,2),float);
#ifdef CHECK_NPK
TYPE(nexttoward(1.0f,1.0L),float);
#endif
TYPE(lrint(1.0f),long);
TYPE(frexp(2.0f,(int*)0),float);
TYPE(remquo(2.0f,1.0,(int*)0),double);
static int calls;
static float take(void) { ++calls; return 2.0f; }
int main(void) {
    if (pow(take(),3)!=8 || calls!=1) return 1;
    if (fma(take(),1.0f,0.0f)!=2 || calls!=2) return 2;
    double complex z=sqrt(CMPLX(-4,-0.0));
    if (creal(z)!=0 || cimag(z)!=-2 || fabs(z)!=2) return 3;
    if (cimag(conj(CMPLXL(1,3)))!=-3) return 4;
    int e=0;
    if (frexp(take(),&e)!=0.5f || e!=2 || calls!=3) return 5;
    double (*p)(double)=(sin);
    return p(0)!=0;
}
