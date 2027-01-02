#ifndef NPKLIBC_BITS_ONCE_H
#define NPKLIBC_BITS_ONCE_H
#include <bits/thread_types.h>
typedef __npk_once_t once_flag;
#define ONCE_FLAG_INIT 0
void call_once(once_flag *, void (*)(void));
#endif
