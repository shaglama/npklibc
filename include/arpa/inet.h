#ifndef NPKLIBC_ARPA_INET_H
#define NPKLIBC_ARPA_INET_H
#include <bits/features.h>
#include <netinet/in.h>
__NPK_BEGIN
int inet_pton(int, const char *__restrict, void *__restrict);
const char *inet_ntop(int, const void *__restrict, char *__restrict, socklen_t);
in_addr_t inet_addr(const char *);
char *inet_ntoa(struct in_addr);
#if __NPK_DEFAULT
int inet_aton(const char *, struct in_addr *);
in_addr_t inet_network(const char *);
struct in_addr inet_makeaddr(in_addr_t, in_addr_t);
in_addr_t inet_netof(struct in_addr);
in_addr_t inet_lnaof(struct in_addr);
#endif
__NPK_END
#endif
