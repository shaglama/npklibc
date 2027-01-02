#ifndef NPKLIBC_STDCKDINT_H
#define NPKLIBC_STDCKDINT_H
#include <bits/features.h>

#undef __STDC_VERSION_STDCKDINT_H__
#undef ckd_add
#undef ckd_sub
#undef ckd_mul

#define __STDC_VERSION_STDCKDINT_H__ 202311L
#define ckd_add(r, a, b) ((__NPK_BOOL)__builtin_add_overflow((a), (b), (r)))
#define ckd_sub(r, a, b) ((__NPK_BOOL)__builtin_sub_overflow((a), (b), (r)))
#define ckd_mul(r, a, b) ((__NPK_BOOL)__builtin_mul_overflow((a), (b), (r)))

#endif
