#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)

/* Each input and successful output ends immediately before a guard page. */
static unsigned char *edge(void)
{
    unsigned char *p=mmap(NULL,8192,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    CHECK(p!=MAP_FAILED && !mprotect(p+4096,4096,PROT_NONE));
    return p+4096;
}

int main(void)
{
    uint16_t (*to16)(uint16_t)=htons, (*from16)(uint16_t)=ntohs;
    uint32_t (*to32)(uint32_t)=htonl, (*from32)(uint32_t)=ntohl;
    for (unsigned i=0;i<65536;i++) {
        unsigned j=(i>>8)|((i&255)<<8);
        CHECK(to16(i)==j && from16(j)==i);
        uint32_t x=i*65537U+0x80ff407fU;
        uint32_t y=(x>>24)|((x>>8)&0xff00)|((x<<8)&0xff0000)|(x<<24);
        CHECK(to32(x)==y && from32(y)==x);
    }
    struct in6_addr zero=IN6ADDR_ANY_INIT, one=IN6ADDR_LOOPBACK_INIT, a;
    CHECK(IN6_IS_ADDR_UNSPECIFIED(&in6addr_any) && IN6_IS_ADDR_LOOPBACK(&in6addr_loopback));
    CHECK(IN6_ARE_ADDR_EQUAL(&zero,&in6addr_any) && IN6_ARE_ADDR_EQUAL(&one,&in6addr_loopback));
    CHECK(!IN6_IS_ADDR_V4COMPAT(&one) && !IN6_IS_ADDR_V4MAPPED(&zero));
    CHECK(inet_pton(AF_INET6,"::ffff:192.0.2.1",&a)==1 && IN6_IS_ADDR_V4MAPPED(&a));
    CHECK(inet_pton(AF_INET6,"::2",&a)==1 && IN6_IS_ADDR_V4COMPAT(&a));
    CHECK(inet_pton(AF_INET6,"fea0::1",&a)==1 && IN6_IS_ADDR_LINKLOCAL(&a));
    CHECK(inet_pton(AF_INET6,"fec0::1",&a)==1 && IN6_IS_ADDR_SITELOCAL(&a));
    CHECK(inet_pton(AF_INET6,"ff02::1",&a)==1 && IN6_IS_ADDR_MULTICAST(&a) && IN6_IS_ADDR_MC_LINKLOCAL(&a));
    CHECK(inet_pton(AF_INET6,"ff0e::1",&a)==1 && IN6_IS_ADDR_MC_GLOBAL(&a));
    char line[8192];
    CHECK(inet_pton(AF_UNIX,"0",&a)==-1 && errno==EAFNOSUPPORT);
    CHECK(!inet_ntop(AF_UNIX,&a,line,sizeof line) && errno==EAFNOSUPPORT);

#ifdef NPK
    unsigned char raw[32];
    struct in6_addr *ptr=&one;
    CHECK(IN6_IS_ADDR_LOOPBACK(ptr++) && ptr==&one+1);
    CHECK(inet_pton(AF_INET6,"abcd:123::5",raw+1)==1);
    CHECK(inet_ntop(AF_INET6,raw+1,line,sizeof line)==line && !strcmp(line,"abcd:123::5"));
#endif
    unsigned char *input=edge(),*bytes=edge(),*out=edge();
    const char hex[]="0123456789abcdef";
    while (fgets(line,sizeof line,stdin)) {
        size_t n=strlen(line);
        CHECK(n>=2 && n<4096 && line[n-1]=='\n');
        line[n-1]=0;
        int family=line[0]=='4'?AF_INET:AF_INET6, size=family==AF_INET?4:16;
        char *s=(char *)input-(n-1);
        memcpy(s,line+1,n-1);
        unsigned char *p=bytes-size;
        memset(p-1,0xa5,size+1);
        errno=EDOM;
        int ok=inet_pton(family,s,p);
        CHECK((ok==0 || ok==1) && p[-1]==0xa5);
#ifdef NPK
        CHECK(errno==EDOM);
        if (!ok) for (int i=0;i<size;i++) CHECK(p[i]==0xa5);
#endif
        if (!ok) { puts("-"); continue; }
        char text[INET6_ADDRSTRLEN];
        CHECK(inet_ntop(family,p,text,sizeof text)==text);
        n=strlen(text)+1;
        char *exact=(char *)out-n;
        memset(exact-1,0x55,n+1);
        CHECK(inet_ntop(family,p,exact,n)==exact && !memcmp(exact,text,n) && exact[-1]==0x55);
        for (size_t length=0;length<n;length++) {
            memset(exact,0x55,n);
            CHECK(!inet_ntop(family,p,exact,length) && errno==ENOSPC);
            CHECK(exact[length]==0x55);
#ifdef NPK
            for (size_t i=0;i<length;i++) CHECK(exact[i]==0x55);
#endif
        }
        for (int i=0;i<size;i++) {
            putchar(hex[p[i]>>4]);
            putchar(hex[p[i]&15]);
        }
        putchar(' ');
        puts(text);
    }
    CHECK(feof(stdin));
    return 0;
}
