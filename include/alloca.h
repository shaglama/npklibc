#ifndef NPKLIBC_ALLOCA_H
#define NPKLIBC_ALLOCA_H
#include <bits/size_t.h>
#include <bits/features.h>
__NPK_BEGIN
void *alloca(size_t);
#define alloca(size) __builtin_alloca(size)
__NPK_END
#endif
