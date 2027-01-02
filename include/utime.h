#ifndef NPKLIBC_UTIME_H
#define NPKLIBC_UTIME_H
#include <sys/types.h>
#include <bits/features.h>
__NPK_BEGIN
struct utimbuf { time_t actime, modtime; };
int utime(const char *, const struct utimbuf *);
__NPK_END
#endif
