#include <netdb.h>
#include <sys/socket.h>
#include <stddef.h>

_Static_assert(sizeof(struct hostent)==32 && offsetof(struct hostent,h_addr_list)==24, "host entry");
_Static_assert(sizeof(struct servent)==32 && offsetof(struct servent,s_port)==16 &&
               offsetof(struct servent,s_proto)==24, "service entry");
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || _POSIX_C_SOURCE >= 200112L || _XOPEN_SOURCE >= 600
_Static_assert(sizeof(struct addrinfo)==48 && offsetof(struct addrinfo,ai_addrlen)==16 &&
               offsetof(struct addrinfo,ai_addr)==24 && offsetof(struct addrinfo,ai_canonname)==32 &&
               offsetof(struct addrinfo,ai_next)==40,"addrinfo");
_Static_assert(sizeof(&getaddrinfo)==8 && sizeof(&getnameinfo)==8 && sizeof(&freeaddrinfo)==8 &&
               sizeof(&gai_strerror)==8 && AI_NUMERICSERV==1024,"resolver");
#else
int getaddrinfo,getnameinfo,freeaddrinfo,gai_strerror;
#ifdef AI_CANONNAME
#error address flags leaked
#endif
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE)
_Static_assert(sizeof(&gethostbyname2)==8 && NI_MAXHOST==1025 && NI_MAXSERV==32,"legacy");
#else
int gethostbyname2,hstrerror,h_errno;
#endif
