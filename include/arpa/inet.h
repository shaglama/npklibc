#ifndef NPKLIBC_ARPA_INET_H
#define NPKLIBC_ARPA_INET_H
#include <netinet/in.h>
int inet_pton(int, const char *restrict, void *restrict);
const char *inet_ntop(int, const void *restrict, char *restrict, socklen_t);
in_addr_t inet_addr(const char *);
char *inet_ntoa(struct in_addr);
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE)
int inet_aton(const char *, struct in_addr *);
in_addr_t inet_network(const char *);
struct in_addr inet_makeaddr(in_addr_t, in_addr_t);
in_addr_t inet_netof(struct in_addr);
in_addr_t inet_lnaof(struct in_addr);
#endif
#endif
