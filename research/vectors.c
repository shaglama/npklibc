/* One CPU, cached file data, local pipes and Unix datagrams. */
#define _GNU_SOURCE
#include <sys/socket.h>
#include <sys/uio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define NPK_BENCH_CLOCK_ID 3L
#include "timer.h"

#define CHECK(e) do { if (!(e)) _exit(__LINE__); } while (0)
enum { CALLS=10000, BYTES=4096, BATCH=4 };
static unsigned long row[15]={CALLS,CALLS};
static unsigned char input[BYTES+1],output[BYTES+1];
static struct iovec src[1024],dst[1024];

static void split(int n)
{
    for (int i=0;i<n;i++) {
        int base=BYTES*i/n, len=BYTES*(i+1)/n-base;
        src[i].iov_base=input+1+base;
        dst[i].iov_base=output+1+base;
        src[i].iov_len=dst[i].iov_len=len;
    }
    memset(output,0,sizeof output);
}

static void check_data(void)
{
    CHECK(!output[0] && !memcmp(input+1,output+1,BYTES));
}

static void file_io(int fd)
{
    unsigned long start=now();
    for (int i=0;i<CALLS;i++) CHECK(pwrite(fd,input+1,BYTES,1)==BYTES);
    row[2]=now()-start;
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(pread(fd,output+1,BYTES,1)==BYTES);
    row[3]=now()-start;
    check_data();
    const int counts[]={1,8,9,1024};
    for (int k=0;k<4;k++) {
        int n=counts[k];
        split(n);
        start=now();
        for (int i=0;i<CALLS;i++) CHECK(preadv(fd,dst,n,1)==BYTES);
        row[4+k]=now()-start;
        check_data();
    }
    split(8);
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(pwritev(fd,src,8,1)==BYTES);
    row[8]=now()-start;
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(preadv2(fd,dst,8,1,0)==BYTES);
    row[9]=now()-start;
    check_data();
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(pwritev2(fd,src,8,1,0)==BYTES);
    row[10]=now()-start;
    CHECK(!lseek(fd,0,SEEK_CUR));
}

static void messages(int a,int b,int fd)
{
    struct mmsghdr tx[BATCH]={0},rx[BATCH]={0};
    for (int i=0;i<BATCH;i++) {
        tx[i].msg_hdr.msg_iov=&src[i*2];
        rx[i].msg_hdr.msg_iov=&dst[i*2];
        tx[i].msg_hdr.msg_iovlen=rx[i].msg_hdr.msg_iovlen=2;
    }
    split(8);
    unsigned long start=now();
    for (int i=0;i<CALLS;i++) {
        for (int j=0;j<BATCH;j++) CHECK(sendmsg(a,&tx[j].msg_hdr,0)==BYTES/BATCH);
        for (int j=0;j<BATCH;j++) CHECK(recvmsg(b,&rx[j].msg_hdr,0)==BYTES/BATCH);
    }
    row[12]=now()-start;
    check_data();
    split(8);
    start=now();
    for (int i=0;i<CALLS;i++) {
        CHECK(sendmmsg(a,tx,BATCH,0)==BATCH);
        CHECK(recvmmsg(b,rx,BATCH,0,NULL)==BATCH);
    }
    row[13]=now()-start;
    for (int j=0;j<BATCH;j++) CHECK(rx[j].msg_len==BYTES/BATCH && tx[j].msg_len==BYTES/BATCH);
    check_data();

    union { struct cmsghdr align; unsigned char bytes[CMSG_SPACE(sizeof(int))]; } out={0},in={0};
    struct iovec tag={input+1,1},peer={output+1,1};
    struct msghdr send={.msg_iov=&tag,.msg_iovlen=1,.msg_control=out.bytes,.msg_controllen=sizeof out.bytes};
    struct msghdr recv={.msg_iov=&peer,.msg_iovlen=1,.msg_control=in.bytes};
    struct cmsghdr *h=CMSG_FIRSTHDR(&send);
    h->cmsg_len=CMSG_LEN(sizeof fd);
    h->cmsg_type=SCM_RIGHTS;
    h->cmsg_level=SOL_SOCKET;
    memcpy(CMSG_DATA(h),&fd,sizeof fd);
    start=now();
    for (int i=0;i<CALLS;i++) {
        recv.msg_controllen=sizeof in.bytes;
        CHECK(sendmsg(a,&send,0)==1 && recvmsg(b,&recv,MSG_CMSG_CLOEXEC)==1);
        h=CMSG_FIRSTHDR(&recv);
        int copy;
        CHECK(h && h->cmsg_type==SCM_RIGHTS && h->cmsg_len==CMSG_LEN(sizeof copy));
        memcpy(&copy,CMSG_DATA(h),sizeof copy);
        CHECK(!close(copy));
    }
    row[14]=now()-start;
}

int main(void)
{
    for (int i=1;i<=BYTES;i++) input[i]=(unsigned char)(i*71);
    char path[]="build/bench/vectors/data-XXXXXX";
    int fd=mkstemp(path),p[2];
    CHECK(fd>=0 && !unlink(path));
    file_io(fd);
    CHECK(!pipe(p));
    split(8);
    unsigned long start=now();
    for (int i=0;i<CALLS;i++) {
        CHECK(writev(p[1],src,8)==BYTES);
        CHECK(readv(p[0],dst,8)==BYTES);
    }
    row[11]=now()-start;
    check_data();
    CHECK(!close(p[0]) && !close(p[1]));
    CHECK(!socketpair(AF_UNIX,SOCK_DGRAM,0,p));
    messages(p[0],p[1],fd);
    CHECK(!close(p[0]) && !close(p[1]) && !close(fd));
    return write(1,row,sizeof row)!=sizeof row;
}
