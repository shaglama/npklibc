#define _GNU_SOURCE
#include <sys/uio.h>
#include <sys/mman.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define CHECK(e) do { if (!(e)) _Exit(__LINE__); } while (0)

static void offsets(int fd)
{
    const off_t high=(1L<<32)+37;
    char buf[24];
    struct iovec v[3]={{"XY",2},{NULL,0},{"Z!",2}}, r[2]={{buf,1},{buf+1,3}};
    CHECK(write(fd,"abcdefgh",8)==8 && lseek(fd,3,SEEK_SET)==3);
    errno=EDOM;
    CHECK(pwrite(fd,"P",1,high)==1 && pread(fd,buf,1,high)==1 && buf[0]=='P');
    CHECK(errno==EDOM && lseek(fd,0,SEEK_CUR)==3);
    CHECK(pwritev(fd,v,3,high+1)==4);
    CHECK(preadv(fd,r,2,high)==4 && !memcmp(buf,"PXYZ",4));
    CHECK(lseek(fd,0,SEEK_CUR)==3);
    CHECK(pwritev2(fd,v,3,high+5,0)==4);
    CHECK(preadv2(fd,r,2,high+4,0)==4 && !memcmp(buf,"!XYZ",4));
    CHECK(lseek(fd,0,SEEK_CUR)==3);
    CHECK(pread(fd,buf,9,high)==9 && !memcmp(buf,"PXYZ!XYZ!",9));
    memset(buf,1,sizeof buf);
    CHECK(pread(fd,buf,9,37)==9);
    for (int i=0;i<9;i++) CHECK(!buf[i]);
    CHECK(lseek(fd,0,SEEK_END)==high+9);
    CHECK(!ftruncate(fd,8) && lseek(fd,1,SEEK_SET)==1);
    CHECK(preadv2(fd,r,2,-1,0)==4 && !memcmp(buf,"bcde",4));
    CHECK(lseek(fd,0,SEEK_CUR)==5);
    CHECK(pwritev2(fd,v,3,-1,0)==4 && lseek(fd,0,SEEK_CUR)==9);
    CHECK(pwritev2(fd,v,3,0,RWF_APPEND)==4 && lseek(fd,0,SEEK_CUR)==9);
    CHECK(pread(fd,buf,sizeof buf,0)==13 && !memcmp(buf,"abcdeXYZ!XYZ!",13));
    CHECK(pwritev2(fd,v,3,-1,RWF_APPEND)==4 && lseek(fd,0,SEEK_CUR)==17);
    CHECK(pread(fd,buf,4,13)==4 && !memcmp(buf,"XYZ!",4));
    CHECK(pread(fd,buf,1,-1)==-1 && errno==EINVAL);
    CHECK(pwrite(fd,"X",1,-1)==-1 && errno==EINVAL);
    CHECK(preadv(fd,r,2,-1)==-1 && errno==EINVAL);
    CHECK(pwritev(fd,v,3,-1)==-1 && errno==EINVAL);
    CHECK(preadv2(fd,r,2,-2,0)==-1 && errno==EINVAL);
    CHECK(pwritev2(fd,v,3,-2,0)==-1 && errno==EINVAL);
    CHECK(preadv2(fd,r,2,0,0x40000000)==-1 && errno==EOPNOTSUPP);
    CHECK(pwritev2(fd,v,3,0,0x40000000)==-1 && errno==EOPNOTSUPP);
    CHECK(lseek(fd,0,SEEK_CUR)==17);
    /* Linux honors O_APPEND even for pwrite. The cursor stays put. */
    CHECK(!fcntl(fd,F_SETFL,O_APPEND));
    CHECK(pwrite(fd,"A",1,0)==1 && pwritev(fd,v,3,0)==4);
    CHECK(lseek(fd,0,SEEK_CUR)==17 && pread(fd,buf,5,17)==5 && !memcmp(buf,"AXYZ!",5));
    CHECK(!fcntl(fd,F_SETFL,0));
#ifdef NPK
    CHECK(pwrite64(fd,"Q",1,high)==1 && pread64(fd,buf,1,high)==1 && buf[0]=='Q');
    CHECK(pwritev64(fd,v,3,high)==4 && preadv64(fd,r,2,high)==4 && !memcmp(buf,"XYZ!",4));
    CHECK(pwritev64v2(fd,v,3,high+4,0)==4);
    memset(buf,0,sizeof buf);
    CHECK(preadv64v2(fd,r,2,high+4,0)==4 && !memcmp(buf,"XYZ!",4));
    CHECK(lseek(fd,0,SEEK_CUR)==17);
#endif
}

static void limits(int fd)
{
    CHECK(UIO_MAXIOV==1024 && IOV_MAX==1024 && sysconf(_SC_IOV_MAX)==1024);
    struct iovec v[1025];
    char bytes[1025],copy[1025];
    for (int i=0;i<1025;i++) {
        bytes[i]=(char)(i*37+19);
        v[i].iov_base=bytes+i;
        v[i].iov_len=1;
    }
    CHECK(!ftruncate(fd,0) && !lseek(fd,0,SEEK_SET));
    CHECK(!readv(fd,v,0) && !writev(fd,v,0));
    CHECK(writev(fd,v,1025)==-1 && errno==EINVAL);
    CHECK(readv(fd,v,1025)==-1 && errno==EINVAL);
    CHECK(!lseek(fd,0,SEEK_CUR));
    CHECK(writev(fd,v,1024)==1024);
    for (int i=0;i<1025;i++) v[i].iov_base=copy+i;
    CHECK(!lseek(fd,0,SEEK_SET) && readv(fd,v,1024)==1024);
    CHECK(!memcmp(copy,bytes,1024) && !readv(fd,v,1));
    CHECK(writev(-1,v,2)==-1 && errno==EBADF);
    CHECK(readv(-1,v,2)==-1 && errno==EBADF);
}

static void boundaries(int fd)
{
    unsigned char *p=mmap(NULL,16384,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    CHECK(p!=MAP_FAILED && !mprotect(p+4096,4096,PROT_NONE) && !mprotect(p+12288,4096,PROT_NONE));
    for (int i=0;i<4096;i++) p[i]=(unsigned char)(i*31);
    const int lengths[]={0,1,2,17,2047,2048,2049,4095,4096};
    for (int k=0;k<9;k++) {
        int n=lengths[k];
        unsigned char *src=p+4096-n,*dst=p+12288-n;
        memset(dst,0x55,n);
        struct iovec w[4]={{src,n/2},{NULL,0},{src+n/2,n-n/2},{"END",3}};
        struct iovec r[4]={{dst,n/3},{NULL,0},{dst+n/3,n-n/3},{NULL,0}};
        CHECK(!ftruncate(fd,0) && !lseek(fd,0,SEEK_SET));
        CHECK(writev(fd,w,4)==n+3 && !lseek(fd,0,SEEK_SET));
        char tail[6]="-----";
        r[3].iov_base=tail;
        r[3].iov_len=5;
        CHECK(readv(fd,r,4)==n+3 && !memcmp(dst,src,n) && !memcmp(tail,"END--",5));
        CHECK(lseek(fd,0,SEEK_CUR)==n+3);
        CHECK(r[2].iov_base==dst+n/3 && r[2].iov_len==(size_t)(n-n/3));
    }
    CHECK(!munmap(p,16384));
}

static void partial(void)
{
    int p[2];
    CHECK(!pipe2(p,O_NONBLOCK));
    int cap=fcntl(p[1],F_GETPIPE_SZ);
    CHECK(cap>=PIPE_BUF && cap<=16777216);
    char *buf=malloc(cap), *copy=malloc(cap);
    CHECK(buf && copy);
    memset(buf,0xa5,cap);
    struct iovec w[3]={{"!",1},{buf,cap},{buf,cap}}, r[2]={{copy,cap/2},{copy+cap/2,cap/2}};
    CHECK(pread(p[0],buf,1,0)==-1 && errno==ESPIPE);
    CHECK(pwrite(p[1],buf,1,0)==-1 && errno==ESPIPE);
    CHECK(preadv(p[0],r,2,0)==-1 && errno==ESPIPE);
    CHECK(pwritev(p[1],w,3,0)==-1 && errno==ESPIPE);
    CHECK(readv(p[0],r,2)==-1 && errno==EAGAIN);
    errno=EDOM;
    CHECK(writev(p[1],w,3)==cap && errno==EDOM);
    CHECK(writev(p[1],w,1)==-1 && errno==EAGAIN);
    CHECK(readv(p[0],r,2)==cap && copy[0]=='!' && !memcmp(copy+1,buf,cap-1));
    CHECK(!close(p[1]) && !readv(p[0],r,2) && !close(p[0]));
    free(copy);
    free(buf);
}

int main(void)
{
    int fd=open("data",O_CREAT|O_EXCL|O_RDWR,0600);
    CHECK(fd>=0 && !unlink("data"));
    offsets(fd);
    limits(fd);
    boundaries(fd);
    partial();
    CHECK(!close(fd));
    return 0;
}
