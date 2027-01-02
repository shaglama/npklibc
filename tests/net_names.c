/* Linux names beyond POSIX in the networking headers, as constants and in use. */
#define _GNU_SOURCE
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define CHECK(c) do { if (!(c)) _Exit(__LINE__); } while (0)
#define SAME(name,value) _Static_assert(name==value,#name)

SAME(AF_NETLINK,16); SAME(PF_NETLINK,16); SAME(AF_PACKET,17); SAME(PF_PACKET,17);
SAME(SOL_IP,0); SAME(SO_BINDTODEVICE,25); SAME(MSG_CONFIRM,0x800); SAME(MSG_FASTOPEN,0x20000000);
SAME(IPPROTO_IGMP,2); SAME(IPPORT_RESERVED,1024);
SAME(TCP_DEFER_ACCEPT,9); SAME(TCP_INFO,11); SAME(TCP_QUICKACK,12); SAME(TCP_CONGESTION,13); SAME(TCP_FASTOPEN,23);
SAME(IFF_UP,1); SAME(IFF_BROADCAST,2); SAME(IFF_DEBUG,4); SAME(IFF_LOOPBACK,8); SAME(IFF_POINTOPOINT,0x10);
SAME(IFF_NOTRAILERS,0x20); SAME(IFF_RUNNING,0x40); SAME(IFF_NOARP,0x80); SAME(IFF_PROMISC,0x100);
SAME(IFF_ALLMULTI,0x200); SAME(IFF_MASTER,0x400); SAME(IFF_SLAVE,0x800); SAME(IFF_MULTICAST,0x1000);
SAME(IFF_PORTSEL,0x2000); SAME(IFF_AUTOMEDIA,0x4000); SAME(IFF_DYNAMIC,0x8000); SAME(IFNAMSIZ,16);
SAME(sizeof(struct ifmap),24); SAME(offsetof(struct ifmap,irq),18); SAME(sizeof(struct ifreq),40);
SAME(offsetof(struct ifreq,ifr_name),0); SAME(offsetof(struct ifreq,ifr_addr),16);
SAME(sizeof(((struct ifreq *)0)->ifr_flags),2); SAME(sizeof(((struct ifreq *)0)->ifr_mtu),4);

int main(void)
{
    CHECK(IN_MULTICAST(0xe0000000U) && IN_MULTICAST(0xefffffffU));
    CHECK(!IN_MULTICAST(0xdfffffffU) && !IN_MULTICAST(0xf0000000U));
    struct sockaddr_un a={.sun_family=AF_UNIX,.sun_path="name"};
    CHECK(SUN_LEN(&a)==offsetof(struct sockaddr_un,sun_path)+4);

    int fd=socket(AF_INET,SOCK_STREAM,0);
    CHECK(fd>=0);
    struct ifreq r={0};
    strcpy(r.ifr_name,"lo");
    CHECK(!ioctl(fd,0x8913,&r) && (r.ifr_flags&IFF_LOOPBACK)); /* SIOCGIFFLAGS */
    CHECK(!ioctl(fd,0x8933,&r) && r.ifr_ifindex==(int)if_nametoindex("lo")); /* SIOCGIFINDEX */
    int v=64;
    socklen_t n=sizeof v;
    CHECK(!setsockopt(fd,SOL_IP,IP_TTL,&v,n) && !getsockopt(fd,SOL_IP,IP_TTL,&v,&n) && v==64);
    CHECK(!getsockopt(fd,IPPROTO_TCP,TCP_QUICKACK,&v,&n) && n==sizeof v);
    v=5;
    CHECK(!setsockopt(fd,IPPROTO_TCP,TCP_DEFER_ACCEPT,&v,n));
    CHECK(!getsockopt(fd,IPPROTO_TCP,TCP_DEFER_ACCEPT,&v,&n) && v>=5);
    char text[16]="";
    n=sizeof text;
    CHECK(!getsockopt(fd,IPPROTO_TCP,TCP_CONGESTION,text,&n) && *text);
    unsigned char info[256];
    n=sizeof info;
    CHECK(!getsockopt(fd,IPPROTO_TCP,TCP_INFO,info,&n) && n>=104 && info[0]==7); /* TCP_CLOSE */
    n=sizeof text;
    CHECK(!getsockopt(fd,SOL_SOCKET,SO_BINDTODEVICE,text,&n) && !n);
    CHECK(!close(fd));
    fd=socket(AF_NETLINK,SOCK_RAW,0);
    CHECK(fd>=0 && !close(fd));
    return 0;
}
