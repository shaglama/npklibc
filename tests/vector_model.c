/* Replay the file operations in message_checks.py. Each request has
   five signed 32-bit fields followed by the bytes for a write. */
#define _GNU_SOURCE
#include <sys/uio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#define CHECK(e) do { if (!(e)) _Exit(__LINE__); } while (0)
enum operation {
    READ_AT, WRITE_AT, SCATTER, GATHER, SCATTER_AT, GATHER_AT,
    SCATTER_V2, GATHER_V2, SET_POS, RESIZE
};

static int get(void *data,size_t size)
{
    size_t done=0;
    while (done<size) {
        ssize_t n=read(0,(char *)data+done,size-done);
        if (!n && !done) return 0;
        CHECK(n>0);
        done+=n;
    }
    return 1;
}

static void put(const void *data,size_t size)
{
    size_t done=0;
    while (done<size) {
        ssize_t n=write(1,(const char *)data+done,size-done);
        CHECK(n>0);
        done+=n;
    }
}

int main(void)
{
    int fd=open("model",O_CREAT|O_EXCL|O_RDWR,0600);
    CHECK(fd>=0);
    int32_t cmd[5];
    unsigned char data[4098];
    struct iovec v[32];
    while (get(cmd,sizeof cmd)) {
        int op=cmd[0],off=cmd[1],len=cmd[2],count=cmd[3],flags=cmd[4];
        CHECK(len>=0 && len<=4096 && count>=1 && count<=32);
        memset(data,0xa5,sizeof data);
        int writing=op==WRITE_AT || op==GATHER || op==GATHER_AT || op==GATHER_V2;
        if (writing) CHECK(get(data+1,len));
        for (int i=0;i<count;i++) {
            int start=i*len/count;
            v[i].iov_base=data+1+start;
            v[i].iov_len=(i+1)*len/count-start;
        }
        ssize_t n=-1;
        switch (op) {
        case READ_AT: n=pread(fd,data+1,len,off); break;
        case WRITE_AT: n=pwrite(fd,data+1,len,off); break;
        case SCATTER: n=readv(fd,v,count); break;
        case GATHER: n=writev(fd,v,count); break;
        case SCATTER_AT: n=preadv(fd,v,count,off); break;
        case GATHER_AT: n=pwritev(fd,v,count,off); break;
        case SCATTER_V2: n=preadv2(fd,v,count,off,0); break;
        case GATHER_V2: n=pwritev2(fd,v,count,off,flags); break;
        case SET_POS: n=lseek(fd,off,SEEK_SET); break;
        case RESIZE: n=ftruncate(fd,off); break;
        }
        CHECK(n>=0 && data[0]==0xa5 && data[len+1]==0xa5);
        int64_t reply[2]={n,lseek(fd,0,SEEK_CUR)};
        put(reply,sizeof reply);
        /* Include the unwritten tail even on a short read. */
        if (!writing) put(data+1,len);
    }
    CHECK(!close(fd));
    return 0;
}
