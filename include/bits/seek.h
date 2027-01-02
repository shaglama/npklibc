#ifndef NPKLIBC_SEEK_H
#define NPKLIBC_SEEK_H
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#include <bits/features.h>
#if __NPK_GNU || __NPK_POSIX(202405L)
#define SEEK_DATA 3
#define SEEK_HOLE 4
#endif
#endif
