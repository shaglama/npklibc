#ifndef NPKLIBC_SYS_UN_H
#define NPKLIBC_SYS_UN_H
#include <sys/socket.h>
#include <bits/features.h>
__NPK_BEGIN
struct sockaddr_un { sa_family_t sun_family; char sun_path[108]; };
#if __NPK_DEFAULT
size_t strlen(const char *);
#define SUN_LEN(s) (sizeof(sa_family_t)+strlen((s)->sun_path))
#endif
__NPK_END
#endif
