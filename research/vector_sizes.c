/* Compare the same unaligned file and buffer with 1, 8 or 9 pieces. */
#define _GNU_SOURCE
#include <sys/uio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define NPK_BENCH_CLOCK_ID 3L
#include "timer.h"

#define CHECK(e) do { if (!(e)) _exit(__LINE__); } while (0)
enum { CALLS=4096, MAX=1048576 };
static unsigned char input[MAX+1], output[MAX+2];

int main(void)
{
    const int sizes[]={0,1,64,2047,2048,2049,4095,4096,4097,16384,65536,MAX};
    enum { N=sizeof sizes/sizeof sizes[0] };
    unsigned long row[2+3*N]={CALLS,CALLS};
    for (int i=1;i<=MAX;i++) input[i]=(unsigned char)(i*71);
    char path[]="build/bench/vector_sizes/data-XXXXXX";
    int fd=mkstemp(path);
    CHECK(fd>=0 && !unlink(path));
    CHECK(pwrite(fd,input+1,MAX,1)==MAX);
    for (int k=0;k<N;k++) {
        int n=sizes[k];
        for (int mode=0;mode<3;mode++) {
            struct iovec v[9];
            int count=mode ? mode+7 : 1;
            for (int i=0;i<count;i++) {
                int base=i*n/count;
                v[i].iov_base=output+1+base;
                v[i].iov_len=(i+1)*n/count-base;
            }
            memset(output,0xa5,n+2);
            unsigned long start=now();
            if (!mode) {
                for (int i=0;i<CALLS;i++) CHECK(pread(fd,output+1,n,1)==n);
            } else {
                for (int i=0;i<CALLS;i++) CHECK(preadv(fd,v,count,1)==n);
            }
            row[2+3*k+mode]=now()-start;
            CHECK(output[0]==0xa5 && output[n+1]==0xa5 && !memcmp(output+1,input+1,n));
        }
    }
    CHECK(!lseek(fd,0,SEEK_CUR) && !close(fd));
    return write(1,row,sizeof row)!=sizeof row;
}
