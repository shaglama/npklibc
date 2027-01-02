#ifndef NPKLIBC_MONETARY_H
#define NPKLIBC_MONETARY_H
#include <bits/features.h>
#include <sys/types.h>
#include <bits/locale.h>
__NPK_BEGIN
ssize_t strfmon(char *__restrict, size_t, const char *__restrict, ...);
ssize_t strfmon_l(char *__restrict, size_t, locale_t, const char *__restrict, ...);
__NPK_END
#endif
