#ifndef NPKLIBC_STDARG_H
#define NPKLIBC_STDARG_H
#include <bits/features.h>
#include <bits/va_list.h>

#if __NPK_C23
#define __STDC_VERSION_STDARG_H__ 202311L
#define va_start(ap, ...) __builtin_va_start(ap, 0)
#else
#define va_start(ap, last) __builtin_va_start(ap, last)
#endif
#define va_end(ap) __builtin_va_end(ap)
#define va_copy(dst, src) __builtin_va_copy(dst, src)
#define va_arg(ap, type) __builtin_va_arg(ap, type)
#endif
