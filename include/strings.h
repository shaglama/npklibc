#ifndef NPKLIBC_STRINGS_H
#define NPKLIBC_STRINGS_H
#include <bits/features.h>
#include <bits/size_t.h>
__NPK_BEGIN
int strcasecmp(const char *, const char *);
int strncasecmp(const char *, const char *, size_t);
#if __NPK_DEFAULT || __NPK_HAS_XOPEN
int ffs(int);
#endif
/* Withdrawn in 2008. */
#if __NPK_DEFAULT || (__NPK_XOPEN(500) && !__NPK_XOPEN(700))
int bcmp(const void *, const void *, size_t);
void bcopy(const void *, void *, size_t);
void bzero(void *, size_t);
char *index(const char *, int);
char *rindex(const char *, int);
#endif
#if __NPK_DEFAULT || __NPK_XOPEN(800)
int ffsl(long);
int ffsll(long long);
#endif
#if __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(700)
#include <bits/locale.h>
int strcasecmp_l(const char *, const char *, locale_t);
int strncasecmp_l(const char *, const char *, size_t, locale_t);
#endif
__NPK_END
#endif
