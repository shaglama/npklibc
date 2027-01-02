#ifndef NPKLIBC_DEVCTL_H
#define NPKLIBC_DEVCTL_H
#include <bits/size_t.h>
int posix_devctl(int, int, void *restrict, size_t, int *restrict);
#endif
