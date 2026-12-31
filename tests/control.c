#define _GNU_SOURCE
#include <sys/socket.h>
#include <sys/mman.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#define CHECK(e) do { if (!(e)) _Exit(__LINE__); } while (0)

union control {
    struct cmsghdr align;
    unsigned char bytes[CMSG_SPACE(sizeof(struct ucred))+CMSG_SPACE(3*sizeof(int))];
};

static void layout(void)
{
    CHECK(sizeof(struct msghdr)==56 && sizeof(struct cmsghdr)==16 && sizeof(struct mmsghdr)==64);
    union control control={0};
    struct msghdr m={.msg_control=control.bytes};
    CHECK(!CMSG_FIRSTHDR(&m));
    for (int n=0;n<16;n++) {
        m.msg_controllen=n;
        CHECK(!CMSG_FIRSTHDR(&m));
    }
    m.msg_controllen=sizeof control.bytes;
    struct cmsghdr *h=CMSG_FIRSTHDR(&m);
    CHECK((void *)h==(void *)control.bytes && CMSG_DATA(h)==control.bytes+16);
    for (size_t n=0;n<25;n++) {
        CHECK(CMSG_LEN(n)==16+n && CMSG_SPACE(n)==16+((n+7)/8)*8);
        h->cmsg_len=CMSG_LEN(n);
        struct cmsghdr *next=CMSG_NXTHDR(&m,h);
        CHECK((unsigned char *)next==control.bytes+CMSG_SPACE(n));
        next->cmsg_len=CMSG_LEN(1);
        next->cmsg_type=13;
        CHECK(CMSG_NXTHDR(&m,h)->cmsg_type==13);
    }
    h->cmsg_len=15;
    CHECK(!CMSG_NXTHDR(&m,h));
#ifdef NPK
    int i=0;
    CHECK(CMSG_SPACE(++i)==24 && i==1);
    struct msghdr *mp=&m;
    CHECK(CMSG_FIRSTHDR(mp++)==h && mp==&m+1);
    h->cmsg_len=CMSG_LEN(1);
    struct cmsghdr *hp=h;
    m.msg_controllen=40;
    CHECK((unsigned char *)CMSG_NXTHDR(--mp,hp++)==control.bytes+24 && mp==&m && hp==h+1);
    m.msg_controllen=39;
    CHECK(!CMSG_NXTHDR(&m,h));
    h->cmsg_len=SIZE_MAX;
    CHECK(!CMSG_NXTHDR(&m,h));
    h->cmsg_len=SIZE_MAX-6;
    CHECK(!CMSG_NXTHDR(&m,h));
    unsigned char *p=mmap(NULL,8192,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    CHECK(p!=MAP_FAILED && !mprotect(p+4096,4096,PROT_NONE));
    m.msg_control=p+4096-40;
    m.msg_controllen=40;
    h=CMSG_FIRSTHDR(&m);
    h->cmsg_len=CMSG_LEN(8);
    struct cmsghdr *last=CMSG_NXTHDR(&m,h);
    CHECK(last && CMSG_DATA(last)==p+4096);
    last->cmsg_len=CMSG_LEN(0);
    CHECK(!CMSG_NXTHDR(&m,last));
    CHECK(!CMSG_NXTHDR(&m,(struct cmsghdr *)(p+4096)));
    CHECK(!CMSG_NXTHDR(&m,(struct cmsghdr *)p));
    CHECK(!munmap(p,8192));
#endif
}

static ssize_t transfer(int sock,int fd,int count)
{
    int fds[3]={fd,fd,fd};
    union control ctrl={0};
    struct iovec data={"!",1};
    struct msghdr m={.msg_iov=&data,.msg_iovlen=1,
                     .msg_control=ctrl.bytes,.msg_controllen=CMSG_SPACE(count*sizeof(int))};
    struct cmsghdr *h=CMSG_FIRSTHDR(&m);
    h->cmsg_level=SOL_SOCKET;
    h->cmsg_type=SCM_RIGHTS;
    h->cmsg_len=CMSG_LEN(count*sizeof(int));
    memcpy(CMSG_DATA(h),fds,count*sizeof(int));
    return sendmsg(sock,&m,0);
}

static void combined(int a,int b,int fd)
{
    int yes=1;
    CHECK(!setsockopt(b,SOL_SOCKET,SO_PASSCRED,&yes,sizeof yes));
    struct ucred peer;
    socklen_t len=sizeof peer;
    CHECK(!getsockopt(b,SOL_SOCKET,SO_PEERCRED,&peer,&len) && len==sizeof peer);
    CHECK(peer.pid==getpid() && peer.uid==geteuid() && peer.gid==getegid());
    CHECK(transfer(a,fd,3)==1);
    char ch=0;
    union control ctrl={0};
    struct iovec data={&ch,1};
    struct msghdr m={.msg_iov=&data,.msg_iovlen=1,.msg_control=ctrl.bytes,.msg_controllen=sizeof ctrl.bytes};
    CHECK(recvmsg(b,&m,MSG_CMSG_CLOEXEC)==1 && ch=='!' && !(m.msg_flags&MSG_CTRUNC));
    CHECK(m.msg_controllen==sizeof ctrl.bytes);
    int seen=0;
    for (struct cmsghdr *h=CMSG_FIRSTHDR(&m);h;h=CMSG_NXTHDR(&m,h)) {
        CHECK(h->cmsg_level==SOL_SOCKET);
        if (h->cmsg_type==SCM_CREDENTIALS) {
            struct ucred id;
            CHECK(h->cmsg_len==CMSG_LEN(sizeof id) && !(seen&1));
            memcpy(&id,CMSG_DATA(h),sizeof id);
            CHECK(id.pid==getpid() && id.uid==getuid() && id.gid==getgid());
            seen|=1;
        } else {
            int fds[3];
            CHECK(h->cmsg_type==SCM_RIGHTS && h->cmsg_len==CMSG_LEN(sizeof fds) && !(seen&2));
            memcpy(fds,CMSG_DATA(h),sizeof fds);
            for (int i=0;i<3;i++) {
                CHECK(fds[i]!=fd && fcntl(fds[i],F_GETFD)==FD_CLOEXEC);
                CHECK(read(fds[i],&ch,1)==1 && ch=='a'+i);
                CHECK(!close(fds[i]));
            }
            seen|=2;
        }
    }
    CHECK(seen==3 && lseek(fd,0,SEEK_CUR)==3 && fcntl(fd,F_GETFD)==0);
    yes=0;
    CHECK(!setsockopt(b,SOL_SOCKET,SO_PASSCRED,&yes,sizeof yes));
}

static void truncated(int a,int b,int fd)
{
    /* Check all three slots, including those after an installed right. */
    int slots[3];
    for (int i=0;i<3;i++) {
        slots[i]=dup(fd);
        CHECK(slots[i]>=0);
    }
    for (int i=0;i<3;i++) CHECK(!close(slots[i]));
    for (int n=0;n<=3;n++) {
        CHECK(transfer(a,fd,3)==1);
        char ch;
        union control ctrl;
        memset(ctrl.bytes,0xa5,sizeof ctrl.bytes);
        struct iovec data={&ch,1};
        size_t cap=n==0?0:n==1?15:n==2?CMSG_LEN(sizeof(int)):CMSG_SPACE(sizeof(int));
        struct msghdr m={.msg_iov=&data,.msg_iovlen=1,.msg_control=ctrl.bytes,.msg_controllen=cap};
        CHECK(recvmsg(b,&m,0)==1 && ch=='!' && (m.msg_flags&MSG_CTRUNC));
        CHECK(m.msg_controllen<=cap && ctrl.bytes[cap]==0xa5);
        struct cmsghdr *h=CMSG_FIRSTHDR(&m);
        if (n<2) CHECK(!h && !m.msg_controllen);
        else {
            int fds[2],count=n-1;
            CHECK(h && h->cmsg_type==SCM_RIGHTS && h->cmsg_len==CMSG_LEN(count*sizeof(int)));
            memcpy(fds,CMSG_DATA(h),count*sizeof(int));
            for (int i=0;i<count;i++) {
                CHECK(fcntl(fds[i],F_GETFD)==0 && !close(fds[i]));
            }
        }
        for (int i=0;i<3;i++) CHECK(fcntl(slots[i],F_GETFD)==-1 && errno==EBADF);
    }
}

static void timestamp(void)
{
    int p[2],on=1;
    CHECK(!socketpair(AF_UNIX,SOCK_DGRAM,0,p));
    CHECK(!setsockopt(p[1],SOL_SOCKET,SO_TIMESTAMPNS,&on,sizeof on));
    CHECK(send(p[0],"T",1,0)==1);
    char ch=0;
    struct iovec v={&ch,1};
    union control ctrl={0};
    struct msghdr m={.msg_iov=&v,.msg_iovlen=1,.msg_control=ctrl.bytes,.msg_controllen=sizeof ctrl.bytes};
    CHECK(recvmsg(p[1],&m,0)==1 && ch=='T' && !(m.msg_flags&MSG_CTRUNC));
    struct cmsghdr *h=CMSG_FIRSTHDR(&m);
    struct timespec stamp;
    CHECK(h && h->cmsg_level==SOL_SOCKET && h->cmsg_type==SCM_TIMESTAMPNS);
    CHECK(h->cmsg_len==CMSG_LEN(sizeof stamp) && !CMSG_NXTHDR(&m,h));
    memcpy(&stamp,CMSG_DATA(h),sizeof stamp);
    CHECK(stamp.tv_sec>0 && stamp.tv_nsec>=0 && stamp.tv_nsec<1000000000);
    CHECK(!close(p[0]) && !close(p[1]));
}

int main(void)
{
    layout();
    timestamp();
    int p[2];
    CHECK(!socketpair(AF_UNIX,SOCK_SEQPACKET,0,p));
    int fd=open("shared",O_RDWR|O_CREAT|O_EXCL,0600);
    CHECK(fd>=0 && !unlink("shared") && write(fd,"abc",3)==3 && !lseek(fd,0,SEEK_SET));
    CHECK(transfer(p[0],-1,1)==-1 && errno==EBADF);
    combined(p[0],p[1],fd);
    truncated(p[0],p[1],fd);
    CHECK(!close(fd) && !close(p[0]) && !close(p[1]));
    return 0;
}
