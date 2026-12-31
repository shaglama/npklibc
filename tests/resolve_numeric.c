#define _GNU_SOURCE
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/mman.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#define CHECK(c) do { if (!(c)) _Exit(__LINE__); } while (0)

/* Compare both directions with Python's ipaddress and the wire port.
   Every input and exact-fit output ends immediately before a guard page. */
int main(void)
{
    unsigned char *p=mmap(NULL,32768,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    CHECK(p!=MAP_FAILED);
    for (int i=4096;i<32768;i+=8192) CHECK(!mprotect(p+i,4096,PROT_NONE));
    for (int row=0;row<2048;row++) {
        struct {
            char address[48],port[6];
            unsigned char family,kind,wire[16],number[2];
        } item;
        size_t done=0;
        while (done<sizeof item) {
            ssize_t n=read(0,(char *)&item+done,sizeof item-done);
            CHECK(n>0);
            done+=n;
        }
        size_t h=strlen(item.address)+1,s=strlen(item.port)+1;
        char *ip=(char *)p+4096-h,*port=(char *)p+12288-s;
        memcpy(ip,item.address,h);
        memcpy(port,item.port,s);
        struct addrinfo hint={0},*a=NULL;
        hint.ai_flags=AI_NUMERICHOST|AI_NUMERICSERV;
        hint.ai_family=item.family;
        hint.ai_socktype=item.kind;
        CHECK(!getaddrinfo(ip,port,&hint,&a) && a && !a->ai_next);
        CHECK(a->ai_family==item.family && a->ai_socktype==item.kind);
        CHECK(a->ai_protocol==(item.kind==SOCK_STREAM?IPPROTO_TCP:IPPROTO_UDP));
        const unsigned char *sa=(const unsigned char *)a->ai_addr;
        CHECK(!memcmp(sa+2,item.number,2));
        CHECK(!memcmp(sa+(item.family==AF_INET?4:8),item.wire,item.family==AF_INET?4:16));
        char *host=(char *)p+20480-h,*service=(char *)p+28672-s;
        CHECK(!getnameinfo(a->ai_addr,a->ai_addrlen,host,h,service,s,NI_NUMERICHOST|NI_NUMERICSERV));
        CHECK(!memcmp(host,ip,h) && !memcmp(port,service,s));
        freeaddrinfo(a);
    }
    CHECK(!munmap(p,32768));
    return 0;
}
