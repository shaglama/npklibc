#ifndef NPKLIBC_DEVCTL_H
#define NPKLIBC_DEVCTL_H
#include <bits/size_t.h>
#include <bits/features.h>
__NPK_BEGIN
int posix_devctl(int, int, void *__restrict, size_t, int *__restrict);
__NPK_END
#endif
