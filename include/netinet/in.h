#ifndef NPKLIBC_NETINET_IN_H
#define NPKLIBC_NETINET_IN_H
#include <sys/socket.h>
#include <stdint.h>
#include <bits/features.h>
__NPK_BEGIN

typedef uint16_t in_port_t;
typedef uint32_t in_addr_t;
struct in_addr { in_addr_t s_addr; };
struct sockaddr_in {
    sa_family_t sin_family;
    in_port_t sin_port;
    struct in_addr sin_addr;
    unsigned char sin_zero[8];
};
struct in6_addr {
    union {
        uint8_t __bytes[16];
        uint16_t __pairs[8];
        uint32_t __words[4];
    } __address;
};
#define s6_addr __address.__bytes
#if __NPK_DEFAULT
#define s6_addr16 __address.__pairs
#define s6_addr32 __address.__words
#endif
struct sockaddr_in6 {
    sa_family_t sin6_family;
    in_port_t sin6_port;
    uint32_t sin6_flowinfo;
    struct in6_addr sin6_addr;
    uint32_t sin6_scope_id;
};
struct ipv6_mreq { struct in6_addr ipv6mr_multiaddr; unsigned int ipv6mr_interface; };
#if __NPK_DEFAULT
struct ip_mreq { struct in_addr imr_multiaddr, imr_interface; };
#endif

#define INET_ADDRSTRLEN 16
#define INET6_ADDRSTRLEN 46
#define INADDR_ANY 0U
#define INADDR_LOOPBACK 0x7f000001U
#define INADDR_BROADCAST 0xffffffffU
#define INADDR_NONE 0xffffffffU
#if __NPK_DEFAULT
#define IN_MULTICAST(a) (((uint32_t)(a) & 0xf0000000U)==0xe0000000U)
#endif
#define IN6ADDR_ANY_INIT {{{0}}}
#define IN6ADDR_LOOPBACK_INIT {{{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1}}}
extern const struct in6_addr in6addr_any, in6addr_loopback;

#define IPPROTO_IP 0
#define IPPROTO_ICMP 1
#define IPPROTO_IGMP 2
#define IPPROTO_TCP 6
#define IPPROTO_UDP 17
#define IPPROTO_IPV6 41
#define IPPROTO_ICMPV6 58
#define IPPROTO_RAW 255
#define IPPORT_RESERVED 1024
#define IP_TOS 1
#define IP_TTL 2
#define IP_MULTICAST_IF 32
#define IP_MULTICAST_TTL 33
#define IP_MULTICAST_LOOP 34
#define IP_ADD_MEMBERSHIP 35
#define IP_DROP_MEMBERSHIP 36
#define IPV6_UNICAST_HOPS 16
#define IPV6_MULTICAST_IF 17
#define IPV6_MULTICAST_HOPS 18
#define IPV6_MULTICAST_LOOP 19
#define IPV6_JOIN_GROUP 20
#define IPV6_LEAVE_GROUP 21
#define IPV6_V6ONLY 26

uint16_t htons(uint16_t);
uint16_t ntohs(uint16_t);
uint32_t htonl(uint32_t);
uint32_t ntohl(uint32_t);

/* All address tests evaluate each pointer once, including expressions
   which advance through an array of addresses. */
static inline int __npk_in6_equal(const struct in6_addr *a, const struct in6_addr *b)
{
    for (int i=0;i<16;i++) if (a->s6_addr[i]!=b->s6_addr[i]) return 0;
    return 1;
}
static inline int __npk_in6_prefix(const struct in6_addr *a, unsigned prefix)
{
    return a->s6_addr[0]==0xfe && (a->s6_addr[1]&0xc0)==prefix;
}
static inline int __npk_in6_v4(const struct in6_addr *a, int mapped)
{
    for (int i=0;i<10;i++) if (a->s6_addr[i]) return 0;
    if (mapped) return a->s6_addr[10]==255 && a->s6_addr[11]==255;
    return !a->s6_addr[10] && !a->s6_addr[11] &&
        (a->s6_addr[12] || a->s6_addr[13] || a->s6_addr[14] || a->s6_addr[15]>1);
}
static inline int __npk_in6_scope(const struct in6_addr *a, int scope)
{
    return a->s6_addr[0]==255 && (a->s6_addr[1]&15)==scope;
}
#define IN6_ARE_ADDR_EQUAL(a,b) __npk_in6_equal((a),(b))
#define IN6_IS_ADDR_UNSPECIFIED(a) __npk_in6_equal((a),&in6addr_any)
#define IN6_IS_ADDR_LOOPBACK(a) __npk_in6_equal((a),&in6addr_loopback)
#define IN6_IS_ADDR_LINKLOCAL(a) __npk_in6_prefix((a),0x80)
#define IN6_IS_ADDR_SITELOCAL(a) __npk_in6_prefix((a),0xc0)
#define IN6_IS_ADDR_V4MAPPED(a) __npk_in6_v4((a),1)
#define IN6_IS_ADDR_V4COMPAT(a) __npk_in6_v4((a),0)
#define IN6_IS_ADDR_MULTICAST(a) ((a)->s6_addr[0]==255)
#define IN6_IS_ADDR_MC_NODELOCAL(a) __npk_in6_scope((a),1)
#define IN6_IS_ADDR_MC_INTFACELOCAL(a) __npk_in6_scope((a),1)
#define IN6_IS_ADDR_MC_LINKLOCAL(a) __npk_in6_scope((a),2)
#define IN6_IS_ADDR_MC_SITELOCAL(a) __npk_in6_scope((a),5)
#define IN6_IS_ADDR_MC_ORGLOCAL(a) __npk_in6_scope((a),8)
#define IN6_IS_ADDR_MC_GLOBAL(a) __npk_in6_scope((a),14)
__NPK_END
#endif
