#define _GNU_SOURCE
#include <sys/epoll.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <poll.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)

static volatile sig_atomic_t hits;
static void handle(int sig) { hits+=sig==SIGUSR1; }
static long now(void)
{
    struct timespec t;
    CHECK(!clock_gettime(CLOCK_MONOTONIC,&t));
    return t.tv_sec*1000000000L+t.tv_nsec;
}

static void deadlines(int ep)
{
    struct timespec t={0,2000000}, bad={0,1000000000};
    struct timeval tv={0,2000};
    struct epoll_event ev;
    CHECK(ppoll(NULL,0,&bad,NULL)==-1 && errno==EINVAL);
    CHECK(pselect(0,NULL,NULL,NULL,&bad,NULL)==-1 && errno==EINVAL);
    long start=now();
    CHECK(!ppoll(NULL,0,&t,NULL) && t.tv_nsec==2000000);
    CHECK(!pselect(0,NULL,NULL,NULL,&t,NULL) && t.tv_nsec==2000000);
    CHECK(!select(0,NULL,NULL,NULL,&tv));
    CHECK(!poll(NULL,0,2) && !epoll_wait(ep,&ev,1,2));
    CHECK(now()-start>=9000000L);
    CHECK(epoll_wait(ep,&ev,0,0)==-1 && errno==EINVAL);
    CHECK(!epoll_pwait(ep,&ev,1,0,NULL));
#ifdef PWAIT2
    CHECK(!epoll_pwait2(ep,&ev,1,&t,NULL) && t.tv_nsec==2000000);
    CHECK(epoll_pwait2(ep,&ev,1,&bad,NULL)==-1 && errno==EINVAL);
#endif
    sigset_t blocked,empty,old,after;
    CHECK(signal(SIGUSR1,handle)!=SIG_ERR);
    CHECK(!sigemptyset(&blocked) && !sigaddset(&blocked,SIGUSR1) && !sigemptyset(&empty));
    CHECK(!sigprocmask(SIG_BLOCK,&blocked,&old));
    t.tv_sec=1;
    int count=3;
#ifdef PWAIT2
    count++;
#endif
    for (int i=0;i<count;i++) {
        CHECK(!raise(SIGUSR1) && hits==i);
        int r=-2;
        if (!i) r=ppoll(NULL,0,&t,&empty);
        if (i==1) r=pselect(0,NULL,NULL,NULL,&t,&empty);
        if (i==2) r=epoll_pwait(ep,&ev,1,1000,&empty);
#ifdef PWAIT2
        if (i==3) r=epoll_pwait2(ep,&ev,1,&t,&empty);
#endif
        CHECK(r==-1 && errno==EINTR && hits==i+1);
        CHECK(t.tv_sec==1 && t.tv_nsec==2000000);
        CHECK(!sigprocmask(SIG_BLOCK,NULL,&after) && sigismember(&after,SIGUSR1)==1);
    }
    CHECK(!sigprocmask(SIG_SETMASK,&old,NULL));
}

static void bits(int a,int b)
{
    fd_set r,w,e;
    FD_ZERO(&r);
    for (int i=0;i<FD_SETSIZE;i++) CHECK(!FD_ISSET(i,&r));
    for (int i=0;i<FD_SETSIZE;i+=3) FD_SET(i,&r);
    for (int i=0;i<FD_SETSIZE;i++) CHECK(!!FD_ISSET(i,&r)==(i%3==0));
    for (int i=0;i<FD_SETSIZE;i+=3) FD_CLR(i,&r);
    for (int i=0;i<FD_SETSIZE;i++) CHECK(!FD_ISSET(i,&r));
#ifdef NPK
    int i=63;
    fd_set *probe=&r;
    FD_SET(i++,probe++);
    CHECK(i==64 && probe==&r+1 && FD_ISSET(--i,--probe));
    CHECK(i==63 && probe==&r);
    FD_CLR(i++,probe++);
    CHECK(i==64 && probe==&r+1 && !FD_ISSET(63,&r));
    struct timeval zero={0,0};
    struct timespec ts={0,0};
    CHECK(select(FD_SETSIZE+1,NULL,NULL,NULL,&zero)==-1 && errno==EINVAL);
    CHECK(pselect(FD_SETSIZE+1,NULL,NULL,NULL,&ts,NULL)==-1 && errno==EINVAL);
    CHECK(poll(NULL,1UL<<32,0)==-1 && errno==EINVAL);
    CHECK(ppoll(NULL,1UL<<32,&ts,NULL)==-1 && errno==EINVAL);
    errno=EDOM;
    CHECK(!ppoll(NULL,0,&ts,NULL) && errno==EDOM);
#endif
    int high=fcntl(a,F_DUPFD,128);
    CHECK(high>=128 && high<FD_SETSIZE);
    FD_SET(high,&r);
    FD_SET(b,&r);
    w=r;
    e=r;
    struct timeval tv={0,0};
    CHECK(select(high+1,&r,&w,&e,&tv)==3);
    CHECK(FD_ISSET(high,&r) && !FD_ISSET(b,&r) && FD_ISSET(high,&w) && FD_ISSET(b,&w));
    CHECK(!FD_ISSET(high,&e) && !FD_ISSET(b,&e));
    struct timespec t={1,3000000};
    CHECK(pselect(high+1,&r,NULL,NULL,&t,NULL)==1 && FD_ISSET(high,&r));
    CHECK(t.tv_sec==1 && t.tv_nsec==3000000);
    CHECK(!close(high));
    CHECK(select(high+1,&r,NULL,NULL,NULL)==-1 && errno==EBADF);
    struct pollfd p[4]={{-1,POLLIN,99},{a,POLLIN,0},{high,POLLIN,0},{b,POLLOUT,0}};
    CHECK(poll(p,4,0)==3);
    CHECK(!p[0].revents && p[1].revents==POLLIN && p[2].revents==POLLNVAL && p[3].revents==POLLOUT);
    CHECK(ppoll(p,4,NULL,NULL)==3 && p[1].revents==POLLIN);
}

int main(void)
{
    int ep=epoll_create1(EPOLL_CLOEXEC),pair[2];
    CHECK(ep>=0 && (fcntl(ep,F_GETFD)&FD_CLOEXEC));
    CHECK(epoll_create(0)==-1 && errno==EINVAL);
    int compat=epoll_create(1);
    CHECK(compat>=0 && !close(compat));
    deadlines(ep);
    CHECK(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));
    int a=pair[0], b=pair[1];
    uint64_t tag=UINT64_C(0xfedcba9876543210);
    struct epoll_event ev={.events=EPOLLIN|EPOLLONESHOT}, batch[2];
    ev.data.u64=tag;
    CHECK(!epoll_ctl(ep,EPOLL_CTL_ADD,a,&ev));
    CHECK(epoll_ctl(ep,EPOLL_CTL_ADD,a,&ev)==-1 && errno==EEXIST);
    CHECK(!epoll_wait(ep,batch,2,0));
    CHECK(write(b,"Q",1)==1);
    bits(a,b);
    CHECK(epoll_wait(ep,batch,2,1000)==1 && batch[0].data.u64==tag && batch[0].events==EPOLLIN);
    CHECK(!epoll_wait(ep,batch,2,0));
    ev.events=EPOLLIN|EPOLLET|EPOLLRDHUP;
    ev.data.fd=a;
    CHECK(!epoll_ctl(ep,EPOLL_CTL_MOD,a,&ev));
    ev.data.fd=b;
    CHECK(!epoll_ctl(ep,EPOLL_CTL_ADD,b,&ev));
    CHECK(write(a,"R",1)==1);
    CHECK(epoll_pwait(ep,batch,2,1000,NULL)==2);
    int x=batch[0].data.fd,y=batch[1].data.fd;
    CHECK((x==a && y==b) || (x==b && y==a));
    CHECK(batch[0].events==EPOLLIN && batch[1].events==EPOLLIN);
    CHECK(!epoll_wait(ep,batch,2,0));
    char ch;
    CHECK(read(a,&ch,1)==1 && ch=='Q' && read(b,&ch,1)==1 && ch=='R');
    CHECK(!shutdown(b,SHUT_WR));
    CHECK(epoll_wait(ep,batch,2,1000)==1 && (batch[0].events&EPOLLRDHUP));
    CHECK(!epoll_ctl(ep,EPOLL_CTL_DEL,a,NULL));
    CHECK(epoll_ctl(ep,EPOLL_CTL_DEL,a,NULL)==-1 && errno==ENOENT);
    CHECK(!close(a) && !close(b) && !close(ep));
    return 0;
}
