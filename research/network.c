/* Single-thread CPU cost of numeric conversions and local stream operations. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <poll.h>
#include <stdint.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/select.h>
#include <unistd.h>
#define NPK_BENCH_CLOCK_ID 3L
#include "timer.h"

#undef htonl /* Compare exported functions, including optimized glibc callers. */
#define CHECK(e) do { if (!(e)) _exit(__LINE__); } while (0)
enum { CALLS=40000, CONVERSIONS=250000 };

int main(void)
{
    unsigned long row[14]={CONVERSIONS,CALLS}, start;
    unsigned v=0x12345678;
    start=now();
    for (int i=0;i<CONVERSIONS;i++) v=htonl(v);
    row[2]=now()-start;
    CHECK(v==0x12345678);
    const char *text[]={"192.0.2.135","2001:db8:45::abcd:1","::ffff:192.0.2.135"};
    char out[INET6_ADDRSTRLEN];
    struct in6_addr addr;
    for (int k=0;k<3;k++) {
        int family=k ? AF_INET6 : AF_INET;
        start=now();
        for (int i=0;i<CONVERSIONS;i++) CHECK(inet_pton(family,text[k],&addr)==1);
        row[3+2*k]=now()-start;
        start=now();
        for (int i=0;i<CONVERSIONS;i++) CHECK(inet_ntop(family,&addr,out,sizeof out)==out);
        row[4+2*k]=now()-start;
        CHECK(!strcmp(out,text[k]));
    }

    int pair[2],ep=epoll_create1(0);
    CHECK(ep>=0 && !socketpair(AF_UNIX,SOCK_STREAM,0,pair));
    int fd=pair[1];
    CHECK(fd<FD_SETSIZE);
    char msg[64],reply[64];
    memset(msg,'z',sizeof msg);
    start=now();
    for (int i=0;i<CALLS;i++) {
        CHECK(send(pair[0],msg,sizeof msg,0)==sizeof msg);
        CHECK(recv(fd,reply,sizeof reply,0)==sizeof reply);
    }
    row[9]=now()-start;
    CHECK(!memcmp(msg,reply,sizeof msg));
    struct epoll_event ev={.events=EPOLLIN};
    CHECK(!epoll_ctl(ep,EPOLL_CTL_ADD,fd,&ev));
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(!epoll_wait(ep,&ev,1,0));
    row[10]=now()-start;
    CHECK(send(pair[0],"x",1,0)==1);
    struct pollfd p={fd,POLLIN,0};
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(poll(&p,1,0)==1);
    row[11]=now()-start;
    CHECK(p.revents==POLLIN);
    fd_set reads;
    FD_ZERO(&reads);
    FD_SET(fd,&reads);
    start=now();
    for (int i=0;i<CALLS;i++) {
        struct timeval tv={0,0};
        CHECK(select(fd+1,&reads,NULL,NULL,&tv)==1);
    }
    row[12]=now()-start;
    CHECK(FD_ISSET(fd,&reads));
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(epoll_wait(ep,&ev,1,0)==1);
    row[13]=now()-start;
    CHECK(ev.events==EPOLLIN);
    CHECK(!close(ep) && !close(pair[0]) && !close(fd));
    return write(1,row,sizeof row)!=sizeof row;
}
