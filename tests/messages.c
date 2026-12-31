#define _GNU_SOURCE
#include <sys/socket.h>
#include <sys/uio.h>
#include <arpa/inet.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#define CHECK(e) do { if (!(e)) _Exit(__LINE__); } while (0)

static void packets(void)
{
    int p[2];
    CHECK(!socketpair(AF_UNIX,SOCK_DGRAM,0,p));
    char buf[16];
    memset(buf,0x55,sizeof buf);
    struct iovec w[3]={{"a\0b",3},{NULL,0},{"cdef",4}}, r[2]={{buf,2},{buf+2,3}};
    struct msghdr tx={0}, rx={0};
    tx.msg_iov=w;
    tx.msg_iovlen=3;
    rx.msg_iov=r;
    rx.msg_iovlen=2;
    CHECK(recvmsg(p[1],&rx,MSG_DONTWAIT)==-1 && errno==EAGAIN);
    errno=EDOM;
    CHECK(sendmsg(p[0],&tx,0)==7 && errno==EDOM);
    CHECK(recvmsg(p[1],&rx,MSG_PEEK|MSG_TRUNC)==7 && (rx.msg_flags&MSG_TRUNC));
    CHECK(!memcmp(buf,"a\0bcd",5) && buf[5]==0x55);
    r[1].iov_len=8;
    CHECK(recvmsg(p[1],&rx,0)==7 && !(rx.msg_flags&MSG_TRUNC));
    CHECK(!memcmp(buf,"a\0bcdef",7) && buf[7]==0x55);
    tx.msg_iovlen=0;
    CHECK(!sendmsg(p[0],&tx,0) && !recvmsg(p[1],&rx,0));
    CHECK(sendmsg(-1,&tx,0)==-1 && errno==EBADF);
    CHECK(recvmsg(-1,&rx,0)==-1 && errno==EBADF);
    CHECK(!close(p[0]) && !close(p[1]));
    CHECK(!socketpair(AF_UNIX,SOCK_STREAM,0,p));
    tx.msg_iovlen=3;
    CHECK(!close(p[1]));
    CHECK(sendmsg(p[0],&tx,MSG_NOSIGNAL)==-1 && errno==EPIPE);
    CHECK(!close(p[0]));
}

static void addressed(void)
{
    int a=socket(AF_INET,SOCK_DGRAM,0),b=socket(AF_INET,SOCK_DGRAM,0);
    struct sockaddr_in addr={.sin_family=AF_INET}, peer;
    socklen_t len=sizeof addr;
    addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    CHECK(a>=0 && b>=0 && !bind(b,(struct sockaddr *)&addr,len));
    CHECK(!getsockname(b,(struct sockaddr *)&addr,&len));
    struct iovec w={"msg",3};
    struct msghdr tx={.msg_name=&addr,.msg_namelen=sizeof addr,.msg_iov=&w,.msg_iovlen=1};
    CHECK(sendmsg(a,&tx,0)==3);
    char buf[4]={0};
    struct iovec r={buf,sizeof buf};
    struct msghdr rx={.msg_name=&peer,.msg_namelen=sizeof peer,.msg_iov=&r,.msg_iovlen=1};
    CHECK(recvmsg(b,&rx,0)==3 && !memcmp(buf,"msg",4));
    CHECK(rx.msg_namelen==sizeof peer && peer.sin_family==AF_INET && peer.sin_port!=0);
    CHECK(ntohl(peer.sin_addr.s_addr)==INADDR_LOOPBACK);
    tx.msg_name=&peer;
    CHECK(sendmsg(b,&tx,0)==3);
    rx.msg_namelen=2;
    memset(&peer,0x55,sizeof peer);
    CHECK(recvmsg(a,&rx,0)==3 && rx.msg_namelen==sizeof peer);
    CHECK(peer.sin_family==AF_INET && peer.sin_port==0x5555);
    CHECK(!close(a) && !close(b));
}

static void batch(void)
{
    int p[2];
    CHECK(!socketpair(AF_UNIX,SOCK_DGRAM,0,p));
    struct mmsghdr tx[4]={0},rx[4]={0};
    char buf[4][8], src[4][8];
    struct iovec r[4],w[4];
    for (int i=0;i<4;i++) {
        memset(src[i],'A'+i,8);
        memset(buf[i],0,8);
        w[i].iov_base=src[i];
        w[i].iov_len=i*2;
        r[i].iov_base=buf[i];
        r[i].iov_len=5;
        tx[i].msg_hdr.msg_iov=&w[i];
        tx[i].msg_hdr.msg_iovlen=1;
        rx[i].msg_hdr.msg_iov=&r[i];
        rx[i].msg_hdr.msg_iovlen=1;
        tx[i].msg_len=rx[i].msg_len=99;
    }
    CHECK(recvmmsg(p[1],rx,4,MSG_DONTWAIT,NULL)==-1 && errno==EAGAIN);
    CHECK(sendmmsg(p[0],tx,4,0)==4);
    CHECK(recvmmsg(p[1],rx,4,MSG_DONTWAIT|MSG_TRUNC,NULL)==4);
    for (unsigned int i=0;i<4;i++) {
        CHECK(tx[i].msg_len==2*i && rx[i].msg_len==2*i);
        CHECK(!!(rx[i].msg_hdr.msg_flags&MSG_TRUNC)==(i==3));
        int n=i==3?5:(int)(2*i);
        CHECK(!memcmp(buf[i],src[i],n) && !buf[i][n]);
    }
    struct timespec t={1,500000000};
    CHECK(sendmmsg(p[0],tx+1,1,0)==1);
    rx[1].msg_len=77;
    CHECK(recvmmsg(p[1],rx,4,MSG_WAITFORONE,&t)==1);
    CHECK(rx[0].msg_len==2 && rx[1].msg_len==77 && !memcmp(buf[0],"BB",2));
    CHECK(t.tv_sec>=0 && t.tv_nsec>=0 && t.tv_nsec<1000000000);
    t.tv_nsec=1000000000;
    CHECK(recvmmsg(p[1],rx,1,MSG_DONTWAIT,&t)==-1 && errno==EINVAL);
    /* A valid first datagram survives the invalid second entry. */
    static struct iovec many[1025];
    tx[1].msg_hdr.msg_iov=many;
    tx[1].msg_hdr.msg_iovlen=1025;
    tx[1].msg_len=88;
    CHECK(sendmmsg(p[0],tx,3,0)==1 && tx[1].msg_len==88);
    CHECK(recvmmsg(p[1],rx,4,MSG_DONTWAIT,NULL)==1 && !rx[0].msg_len);
    CHECK(sendmmsg(p[0],tx+1,1,0)==-1 && errno==EMSGSIZE);
    CHECK(!close(p[0]) && !close(p[1]));
}

int main(void)
{
    packets();
    addressed();
    batch();
    return 0;
}
