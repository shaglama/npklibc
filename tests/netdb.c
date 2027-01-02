#define _GNU_SOURCE
#include <netdb.h>
#include <arpa/inet.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <unistd.h>
#define CHECK(c) do { if (!(c)) _Exit(__LINE__); } while (0)

static void numeric(const char *ip, const char *port, int family, int type)
{
    struct addrinfo hints={0}, *list=NULL;
    hints.ai_flags=AI_NUMERICHOST|AI_NUMERICSERV|AI_CANONNAME;
    hints.ai_family=family;
    hints.ai_socktype=type;
    int protocol=type==SOCK_STREAM ? IPPROTO_TCP : IPPROTO_UDP;
    CHECK(!getaddrinfo(ip,port,&hints,&list));
    CHECK(list && !list->ai_next && list->ai_addr && list->ai_canonname);
    CHECK(list->ai_family==family && list->ai_addr->sa_family==family);
    CHECK(list->ai_socktype==type && list->ai_protocol==protocol);
    CHECK(list->ai_addrlen==(family==AF_INET?sizeof(struct sockaddr_in):sizeof(struct sockaddr_in6)));
    char host[NI_MAXHOST],serv[NI_MAXSERV];
    int flags=NI_NUMERICHOST|NI_NUMERICSERV;
    CHECK(!getnameinfo(list->ai_addr,list->ai_addrlen,host,sizeof host,serv,sizeof serv,flags));
    CHECK(!strcmp(host,ip) && !strcmp(serv,port));
    size_t h=strlen(ip),s=strlen(port);
    host[h+1]='!';serv[s+1]='!';
    CHECK(!getnameinfo(list->ai_addr,list->ai_addrlen,host,h+1,serv,s+1,flags));
    CHECK(host[h+1]=='!' && serv[s+1]=='!');
    CHECK(getnameinfo(list->ai_addr,list->ai_addrlen,host,h,NULL,0,flags)==EAI_OVERFLOW);
    CHECK(getnameinfo(list->ai_addr,list->ai_addrlen,NULL,0,serv,s,flags)==EAI_OVERFLOW);
    CHECK(getnameinfo(list->ai_addr,2,host,sizeof host,NULL,0,flags)==EAI_FAMILY);
    freeaddrinfo(list);
}

static void defaults(void)
{
    struct addrinfo hints={0}, *list=NULL;
    for (int family=2;family<=10;family+=8) {
        hints.ai_family=family;
        hints.ai_protocol=IPPROTO_TCP;
        for (int bind=0;bind<=1;bind++) {
            hints.ai_flags=bind?AI_PASSIVE:0;
            CHECK(!getaddrinfo(NULL,"8080",&hints,&list));
            CHECK(list && !list->ai_next && list->ai_socktype==SOCK_STREAM);
            char ip[64],port[8];
            CHECK(!getnameinfo(list->ai_addr,list->ai_addrlen,ip,sizeof ip,port,sizeof port,
                              NI_NUMERICHOST|NI_NUMERICSERV));
            CHECK(!strcmp(port,"8080"));
            CHECK(!strcmp(ip,family==AF_INET ? (bind?"0.0.0.0":"127.0.0.1") : (bind?"::":"::1")));
            freeaddrinfo(list);
        }
    }
    hints.ai_flags=AI_V4MAPPED|AI_NUMERICHOST;
    CHECK(!getaddrinfo("192.0.2.7","42",&hints,&list));
    CHECK(list && list->ai_family==AF_INET6 && !list->ai_next);
    struct sockaddr_in6 *v6=(struct sockaddr_in6 *)list->ai_addr;
    CHECK(IN6_IS_ADDR_V4MAPPED(&v6->sin6_addr) && v6->sin6_addr.s6_addr[15]==7);
    freeaddrinfo(list);
    hints.ai_family=AF_UNSPEC;
    hints.ai_protocol=0;
    hints.ai_flags=AI_NUMERICHOST;
    CHECK(!getaddrinfo("192.0.2.9","65535",&hints,&list));
    int seen=0;
    for (struct addrinfo *p=list;p;p=p->ai_next) {
        if (p->ai_socktype==SOCK_STREAM && p->ai_protocol==IPPROTO_TCP) seen|=1;
        if (p->ai_socktype==SOCK_DGRAM && p->ai_protocol==IPPROTO_UDP) seen|=2;
        CHECK(ntohs(((struct sockaddr_in *)p->ai_addr)->sin_port)==65535);
    }
    CHECK(seen==3);
    freeaddrinfo(list);
}

/* A server often binds only the first wildcard address. */
static void wildcard(void)
{
    struct addrinfo h={.ai_flags=AI_PASSIVE,.ai_socktype=SOCK_STREAM},*list=NULL;
    CHECK(!getaddrinfo(NULL,"8080",&h,&list));
    CHECK(list->ai_family==AF_INET && list->ai_next && list->ai_next->ai_family==AF_INET6 && !list->ai_next->ai_next);
    freeaddrinfo(list);
}

/* Raw sockets have no service, but any protocol. */
static void raw(void)
{
    for (int i=0;i<4;i++) {
        struct addrinfo h={.ai_family=i&1?AF_INET6:AF_INET,.ai_socktype=SOCK_RAW,
                           .ai_protocol=i&2?IPPROTO_ICMP:0},*list=NULL;
        CHECK(!getaddrinfo(i&1?"::1":"127.0.0.1",NULL,&h,&list));
        CHECK(list && !list->ai_next && list->ai_family==h.ai_family);
        CHECK(list->ai_socktype==SOCK_RAW && list->ai_protocol==h.ai_protocol);
        CHECK(!((struct sockaddr_in *)list->ai_addr)->sin_port);
        freeaddrinfo(list);
        CHECK(getaddrinfo("127.0.0.1","80",&h,&list)==EAI_SERVICE);
    }
}

/* This address needs no configuration, whatever interfaces exist. */
static void configured(void)
{
    struct addrinfo h={.ai_flags=AI_ADDRCONFIG,.ai_socktype=SOCK_STREAM},*list=NULL;
    CHECK(!getaddrinfo("127.0.0.1","80",&h,&list));
    CHECK(list && !list->ai_next && list->ai_family==AF_INET);
    freeaddrinfo(list);
}

static void errors(void)
{
    struct addrinfo h={0},*list=NULL;
    CHECK(getaddrinfo(NULL,NULL,&h,&list)==EAI_NONAME);
    h.ai_flags=AI_NUMERICHOST;
    CHECK(getaddrinfo("absent.invalid","42",&h,&list)==EAI_NONAME);
    h.ai_flags=AI_NUMERICSERV;
    CHECK(getaddrinfo("127.0.0.1","port",&h,&list)==EAI_NONAME);
    h.ai_flags=0x40000000;
    CHECK(getaddrinfo("127.0.0.1",NULL,&h,&list)==EAI_BADFLAGS);
    h.ai_flags=0;
    h.ai_family=123;
    CHECK(getaddrinfo("127.0.0.1",NULL,&h,&list)==EAI_FAMILY);
    CHECK(*gai_strerror(EAI_NONAME) && *gai_strerror(EAI_FAIL) && *gai_strerror(1234));
#ifdef NPK
    h.ai_family=AF_INET;
    CHECK(getaddrinfo("192.0.2.1","65536",&h,&list)==EAI_SERVICE);
    h.ai_socktype=123;
    CHECK(getaddrinfo("192.0.2.1",NULL,&h,&list)==EAI_SOCKTYPE);
    h.ai_socktype=SOCK_STREAM;
    h.ai_protocol=IPPROTO_UDP;
    CHECK(getaddrinfo("192.0.2.1","80",&h,&list)==EAI_SOCKTYPE);
    // Other protocols take a numeric port. Zero selects their usual type.
    static const int other[][3]={{0,1,3},{0,132,1},{0,136,2},{0,33,6},{5,132,5},{2,1,2}};
    for (size_t i=0;i<sizeof other/sizeof *other;i++) {
        h.ai_socktype=other[i][0];
        h.ai_protocol=other[i][1];
        const char *port=other[i][2]==SOCK_RAW?NULL:"80";
        CHECK(!getaddrinfo("192.0.2.1",port,&h,&list) && !list->ai_next);
        CHECK(list->ai_socktype==other[i][2] && list->ai_protocol==other[i][1]);
        CHECK(((struct sockaddr_in *)list->ai_addr)->sin_port==htons(port?80:0));
        freeaddrinfo(list);
        list=NULL;
        CHECK(getaddrinfo("192.0.2.1","http",&h,&list)==EAI_SERVICE && !list);
    }
    char host[64]="host",port[8]="port";
    struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(12345)};
    int f=NI_NUMERICHOST|NI_NUMERICSERV;
    CHECK(getnameinfo((void *)&a,sizeof a,host,sizeof host,port,5,f)==EAI_OVERFLOW);
    CHECK(!strcmp(host,"host") && !strcmp(port,"port"));
    CHECK(getnameinfo((void *)&a,sizeof a,host,1,port,1,4096)==EAI_BADFLAGS);
    CHECK(getnameinfo((void *)&a,sizeof a,NULL,0,NULL,0,0)==EAI_NONAME);
    freeaddrinfo(NULL);
    struct addrinfo cfg={.ai_flags=AI_ADDRCONFIG|AI_PASSIVE,.ai_socktype=SOCK_STREAM};
    int rc=getaddrinfo(NULL,"0",&cfg,&list);
    CHECK(!rc && list && (list->ai_family==AF_INET || list->ai_family==AF_INET6));
    freeaddrinfo(list);
#endif
}

int main(void)
{
    defaults();
    wildcard();
    raw();
    configured();
    errors();
    numeric("127.0.0.1","0",AF_INET,SOCK_DGRAM);
    numeric("255.255.255.255","65535",AF_INET,SOCK_STREAM);
    numeric("::1","443",AF_INET6,SOCK_STREAM);
    numeric("::ffff:192.0.2.1","53",AF_INET6,SOCK_DGRAM);
    numeric("2001:db8:3::4:5","123",AF_INET6,SOCK_DGRAM);
    numeric("fe80::1%345678","80",AF_INET6,SOCK_STREAM);
    return 0;
}
