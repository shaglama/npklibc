#ifndef NPKLIBC_FENV_H
#define NPKLIBC_FENV_H
#include <bits/features.h>
__NPK_BEGIN
#if __NPK_C23
#define __STDC_VERSION_FENV_H__ 202311L
#endif
/* The 28-byte protected-mode x87 environment and the SSE control register. */
typedef struct { unsigned __x87[7], __mxcsr; } fenv_t;
typedef unsigned short fexcept_t;

#define FE_INVALID 1
#define FE_DIVBYZERO 4
#define FE_OVERFLOW 8
#define FE_UNDERFLOW 16
#define FE_INEXACT 32
#define FE_ALL_EXCEPT 61
#define FE_TONEAREST 0
#define FE_DOWNWARD 1024
#define FE_UPWARD 2048
#define FE_TOWARDZERO 3072
#define FE_DFL_ENV ((const fenv_t *)-1)

int fegetround(void);
int fesetround(int);
int feclearexcept(int);
int fetestexcept(int);
int feraiseexcept(int);
int fegetexceptflag(fexcept_t *, int);
int fesetexceptflag(const fexcept_t *, int);
#if __NPK_C23
int fesetexcept(int);
int fetestexceptflag(const fexcept_t *, int);
#endif
int fegetenv(fenv_t *);
int feholdexcept(fenv_t *);
int fesetenv(const fenv_t *);
int feupdateenv(const fenv_t *);
__NPK_END
#endif
