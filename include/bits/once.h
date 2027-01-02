#ifndef NPKLIBC_BITS_ONCE_H
#define NPKLIBC_BITS_ONCE_H
#include <bits/thread_types.h>
#include <bits/features.h>
__NPK_BEGIN
typedef __npk_once_t once_flag;
#define ONCE_FLAG_INIT 0
void call_once(once_flag *, void (*)(void));
__NPK_END
#endif
