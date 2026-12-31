#define _GNU_SOURCE
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <sys/un.h>
#include <sys/socket.h>
#include <poll.h>
#include <fcntl.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)

union endpoint {
    struct sockaddr sa;
    struct sockaddr_in v4;
    struct sockaddr_in6 v6;
    struct sockaddr_un local;
    struct sockaddr_storage storage;
};

static int option(int fd,int level,int key)
{
    int value=-1;
    socklen_t n=sizeof value;
    CHECK(!getsockopt(fd,level,key,&value,&n) && n==sizeof value);
    return value;
}

static socklen_t local_address(int fd, int family, union endpoint *address)
{
    memset(address,0,sizeof *address);
    address->sa.sa_family=family;
    socklen_t size=sizeof(sa_family_t);
    if (family==AF_INET) {
        size=sizeof address->v4;
        address->v4.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    } else if (family==AF_INET6) {
        size=sizeof address->v6;
        address->v6.sin6_addr=in6addr_loopback;
        int yes=1;
        CHECK(!setsockopt(fd,IPPROTO_IPV6,IPV6_V6ONLY,&yes,sizeof yes));
    }
    /* Linux autobinds a unique abstract name for a family-only Unix address. */
    CHECK(!bind(fd,&address->sa,size));
    socklen_t n=sizeof *address;
    CHECK(!getsockname(fd,&address->sa,&n) && address->sa.sa_family==family);
    if (family==AF_UNIX) CHECK(n>size+1 && !address->local.sun_path[0]);
    else {
        CHECK(n==size);
        if (family==AF_INET) CHECK(address->v4.sin_port && ntohl(address->v4.sin_addr.s_addr)==INADDR_LOOPBACK);
        else CHECK(address->v6.sin6_port && IN6_IS_ADDR_LOOPBACK(&address->v6.sin6_addr));
    }
    return n;
}

static void ready(int fd,short flag)
{
    struct pollfd p={fd,flag,0};
    CHECK(poll(&p,1,3000)==1 && (p.revents&flag));
}

static void stream(int family)
{
    union endpoint addr,peer;
    int listener=socket(family,SOCK_STREAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
    CHECK(listener>=0 && (fcntl(listener,F_GETFD)&FD_CLOEXEC));
    CHECK((fcntl(listener,F_GETFL)&O_NONBLOCK) && option(listener,SOL_SOCKET,SO_TYPE)==SOCK_STREAM);
    int yes=1;
    CHECK(!setsockopt(listener,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes));
    CHECK(option(listener,SOL_SOCKET,SO_REUSEADDR)==1);
    socklen_t size=local_address(listener,family,&addr);
    CHECK(!listen(listener,2) && option(listener,SOL_SOCKET,SO_ACCEPTCONN));
    CHECK(accept(listener,NULL,NULL)==-1 && errno==EAGAIN);
    int client=socket(family,SOCK_STREAM|SOCK_NONBLOCK,0);
    CHECK(client>=0);
    int rc=connect(client,&addr.sa,size);
    CHECK(!rc || (rc==-1 && errno==EINPROGRESS));
    ready(client,POLLOUT);
    CHECK(option(client,SOL_SOCKET,SO_ERROR)==0);
    ready(listener,POLLIN);
    socklen_t n=sizeof peer;
    int server=accept4(listener,&peer.sa,&n,SOCK_CLOEXEC|SOCK_NONBLOCK);
    CHECK(server>=0 && n>=sizeof(sa_family_t) && peer.sa.sa_family==family);
    CHECK((fcntl(server,F_GETFD)&FD_CLOEXEC) && (fcntl(server,F_GETFL)&O_NONBLOCK));
    n=sizeof peer;
    CHECK(!getpeername(client,&peer.sa,&n) && n==size && !memcmp(&peer,&addr,n));
    memset(&peer,0x33,sizeof peer);
    n=2;
    CHECK(!getpeername(client,&peer.sa,&n) && n==size && peer.sa.sa_family==family);
    CHECK(((unsigned char *)&peer)[2]==0x33);
    if (family!=AF_UNIX) {
        CHECK(!setsockopt(server,IPPROTO_TCP,TCP_NODELAY,&yes,sizeof yes));
        CHECK(option(server,IPPROTO_TCP,TCP_NODELAY)==1);
    }
    char data[8];
    CHECK(recv(server,data,1,0)==-1 && errno==EAGAIN);
    const char msg[]="X\0Y";
    for (int done=0;done<3;) {
        ready(client,POLLOUT);
        int sent=send(client,msg+done,3-done,MSG_NOSIGNAL);
        CHECK(sent>0);
        done+=sent;
    }
    ready(server,POLLIN);
    CHECK(recv(server,data,1,MSG_PEEK)==1 && data[0]=='X');
    for (int done=0;done<3;) {
        ready(server,POLLIN);
        int got=recv(server,data+done,3-done,0);
        CHECK(got>0);
        done+=got;
    }
    CHECK(!memcmp(data,msg,3));
    CHECK(!shutdown(client,SHUT_WR));
    ready(server,POLLIN);
    CHECK(recv(server,data,1,0)==0);
    CHECK(send(server,"!",1,0)==1);
    ready(client,POLLIN);
    CHECK(recv(client,data,1,0)==1 && data[0]=='!');
    CHECK(send(client,"x",1,MSG_NOSIGNAL)==-1 && errno==EPIPE);
    CHECK(!close(server) && !close(client));
    client=socket(family,SOCK_STREAM,0);
    CHECK(client>=0 && !connect(client,&addr.sa,size));
    ready(listener,POLLIN);
    server=accept(listener,NULL,NULL);
    CHECK(server>=0 && !(fcntl(server,F_GETFL)&O_NONBLOCK));
    CHECK(!close(server) && !close(client) && !close(listener));
}

static void datagram(int family)
{
    int a=socket(family,SOCK_DGRAM,0), b=socket(family,SOCK_DGRAM,0);
    CHECK(a>=0 && b>=0);
    union endpoint src,dst,from;
    socklen_t sn=local_address(a,family,&src), dn=local_address(b,family,&dst);
    char data[8]={0};
    CHECK(recv(b,data,1,MSG_DONTWAIT)==-1 && errno==EAGAIN);
    CHECK(sendto(a,"hello",5,0,&dst.sa,dn)==5);
    socklen_t n=sizeof from;
    CHECK(recvfrom(b,data,3,MSG_TRUNC,&from.sa,&n)==5);
    CHECK(n==sn && !memcmp(&from,&src,n) && !memcmp(data,"hel\0",4));
    CHECK(sendto(b,"",0,0,&from.sa,n)==0);
    ready(a,POLLIN);
    CHECK(recvfrom(a,data,1,0,NULL,NULL)==0);
    CHECK(!connect(a,&dst.sa,dn) && send(a,"answer",6,0)==6);
    CHECK(recv(b,data,sizeof data,0)==6 && !memcmp(data,"answer",6));
    CHECK(!close(b) && !close(a));
}

int main(void)
{
    stream(AF_INET);
    stream(AF_INET6);
    stream(AF_UNIX);
    datagram(AF_INET);
    datagram(AF_INET6);
    datagram(AF_UNIX);
    /* A bound but non-listening loopback port cannot be taken by another test. */
    int idle=socket(AF_INET,SOCK_STREAM,0);
    int client=socket(AF_INET,SOCK_STREAM|SOCK_NONBLOCK,0);
    CHECK(idle>=0 && client>=0);
    union endpoint addr;
    socklen_t n=local_address(idle,AF_INET,&addr);
    CHECK(connect(client,&addr.sa,n)==-1 && errno==EINPROGRESS);
    ready(client,POLLOUT);
    CHECK(option(client,SOL_SOCKET,SO_ERROR)==ECONNREFUSED);
    CHECK(option(client,SOL_SOCKET,SO_ERROR)==0);
    CHECK(!close(idle) && !close(client));
    int fds[2];
    CHECK(!socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0,fds));
    CHECK(send(fds[0],"abc",3,0)==3);
    char b[3];
    CHECK(recv(fds[1],b,3,MSG_WAITALL)==3 && !memcmp(b,"abc",3));
    CHECK(!shutdown(fds[1],SHUT_RDWR));
    CHECK(!close(fds[0]) && !close(fds[1]));
    CHECK(socket(-1,SOCK_STREAM,0)==-1 && errno==EAFNOSUPPORT);
    CHECK(listen(-1,1)==-1 && errno==EBADF);
    return 0;
}
