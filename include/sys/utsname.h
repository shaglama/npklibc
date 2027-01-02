#ifndef NPKLIBC_SYS_UTSNAME_H
#define NPKLIBC_SYS_UTSNAME_H
#include <bits/features.h>
__NPK_BEGIN
struct utsname {
    char sysname[65];
    char nodename[65];
    char release[65];
    char version[65];
    char machine[65];
#if __NPK_GNU
    char domainname[65];
#else
    char __domainname[65];
#endif
};
int uname(struct utsname *);
__NPK_END
#endif
