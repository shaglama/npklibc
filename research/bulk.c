/* Hot-buffer controls for the two SQLite byte loops. Count thread CPU time. */
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#define NPK_BENCH_CLOCK_ID 3L
#include "timer.h"

static unsigned char src[65538], dst[65538];

int main(void)
{
    static const size_t sizes[]={0,1,8,16,32,64,256,2047,2048,2049,4096,65536};
    for (size_t i=0;i<sizeof src;i++) src[i]=(unsigned char)(i*37+11);
    for (size_t k=0;k<sizeof sizes/sizeof *sizes;k++) {
        size_t n=sizes[k];
        size_t reps=4000000/(n+8)+500;
        for (size_t off=0;off<=1;off++) {
            dst[0]=dst[off+n]=123;
            unsigned long start=now();
            for (size_t j=0;j<reps;j++) {
                __asm__ volatile ("" ::: "memory");
                memset(dst+off,(int)j,n);
            }
            unsigned long fill=now()-start;
            if (dst[off+n]!=123 || (off && dst[0]!=123)) return 1;
            for (size_t i=0;i<n;i++) if (dst[off+i]!=(unsigned char)(reps-1)) return 2;
            start=now();
            for (size_t j=0;j<reps;j++) {
                __asm__ volatile ("" ::: "memory");
                memcpy(dst+off,src,n);
            }
            unsigned long copy=now()-start;
            if (dst[off+n]!=123 || (off && dst[0]!=123)) return 3;
            for (size_t i=0;i<n;i++) if (dst[off+i]!=src[i]) return 4;
            printf("memset+%zu %zu %zu %lu\n",off,n,reps,fill);
            printf("memcpy+%zu %zu %zu %lu\n",off,n,reps,copy);
            for (int mode=0;mode<3;mode++) {
                size_t pos=mode==2 && n ? n-1 : 0;
                if (mode && n) dst[off+pos]^=255;
                int sign=(dst[off+pos]>src[pos])-(dst[off+pos]<src[pos]);
                if (!n) sign=0;
                int sum=0;
                start=now();
                for (size_t j=0;j<reps;j++) {
                    __asm__ volatile ("" ::: "memory");
                    int r=memcmp(dst+off,src,n);
                    sum+=(r>0)-(r<0);
                }
                unsigned long compare=now()-start;
                if (sum!=sign*(int)reps) return 5;
                if (mode && n) dst[off+pos]^=255;
                const char *what=mode==0 ? "equal" : mode==1 ? "first" : "last";
                printf("%s+%zu %zu %zu %lu\n",what,off,n,reps,compare);
            }
        }
    }
    return 0;
}
