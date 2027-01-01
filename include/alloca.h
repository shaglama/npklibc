#ifndef NPKLIBC_ALLOCA_H
#define NPKLIBC_ALLOCA_H
#include <bits/size_t.h>
void *alloca(size_t);
#define alloca(size) __builtin_alloca(size)
#endif
