#ifndef NPKLIBC_MONETARY_H
#define NPKLIBC_MONETARY_H
#include <bits/features.h>
#include <sys/types.h>
#include <bits/locale.h>
ssize_t strfmon(char *restrict, size_t, const char *restrict, ...);
ssize_t strfmon_l(char *restrict, size_t, locale_t, const char *restrict, ...);
#endif
