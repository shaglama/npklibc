/* Each lookup includes validation and result release. Named services
   use http/tcp in the local services file. No hostname lookup here. */
#define _GNU_SOURCE
#include <netdb.h>
#include <arpa/inet.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#define NPK_BENCH_CLOCK_ID 3L
#include "timer.h"
#define CHECK(c) do { if (!(c)) _exit(__LINE__); } while (0)
enum { NUMERIC=50000, FILES=1000 };
static unsigned long forward(const char *node, int family, int flags, int files)
{
    struct addrinfo hints={0};
    hints.ai_family=family;
    hints.ai_socktype=SOCK_STREAM;
    hints.ai_flags=AI_NUMERICHOST|flags|(files?0:AI_NUMERICSERV);
    int reps=files?FILES:NUMERIC;
    unsigned long start=now();
    for (int i=0;i<reps;i++) {
        struct addrinfo *a=NULL;
        CHECK(!getaddrinfo(node,files?"http":"8080",&hints,&a));
        CHECK(a && !a->ai_next && a->ai_family==family && a->ai_protocol==IPPROTO_TCP);
        CHECK(ntohs(((struct sockaddr_in *)a->ai_addr)->sin_port)==(files?80:8080));
        freeaddrinfo(a);
    }
    return now()-start;
}

static unsigned long reverse(const char *node, int family, int files)
{
    struct addrinfo hints={.ai_family=family,.ai_socktype=SOCK_STREAM,
                           .ai_flags=AI_NUMERICHOST|AI_NUMERICSERV},*a=NULL;
    CHECK(!getaddrinfo(node,"80",&hints,&a) && a);
    char host[64],service[32];
    int flags=NI_NUMERICHOST|(files?0:NI_NUMERICSERV);
    int reps=files?FILES:NUMERIC;
    unsigned long start=now();
    for (int i=0;i<reps;i++) {
        CHECK(!getnameinfo(a->ai_addr,a->ai_addrlen,host,sizeof host,service,sizeof service,flags));
    }
    unsigned long ns=now()-start;
    CHECK(!strcmp(host,node) && !strcmp(service,files?"http":"80"));
    freeaddrinfo(a);
    return ns;
}

int main(void)
{
    const char *v4="192.0.2.123",*v6="2001:db8::12:3456";
    unsigned long row[9]={FILES,NUMERIC};
    row[2]=forward(v4,AF_INET,0,0);
    row[3]=forward(v6,AF_INET6,0,0);
    row[4]=forward(v4,AF_INET6,AI_V4MAPPED,0);
    row[5]=reverse(v4,AF_INET,0);
    row[6]=reverse(v6,AF_INET6,0);
    row[7]=forward(v4,AF_INET,0,1);
    row[8]=reverse(v4,AF_INET,1);
    return write(1,row,sizeof row)!=sizeof row;
}
