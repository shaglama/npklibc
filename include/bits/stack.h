#ifndef NPKLIBC_BITS_STACK_H
#define NPKLIBC_BITS_STACK_H
#include <bits/size_t.h>
typedef struct { void *ss_sp; int ss_flags; size_t ss_size; } stack_t;
#endif
