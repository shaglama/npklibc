/* The same local-exec and lookup loops run against all three libraries.
   Time our private image machinery separately, without creating a task. */
#include <errno.h>
#include <unistd.h>
#define NPK_BENCH_CLOCK_ID 3L
#include "timer.h"

#ifdef IMAGE_BYTES
extern void *__npk_tls_create(void *);
extern int __npk_tls_release(void *);
#if IMAGE_BYTES
static _Thread_local volatile unsigned char image[IMAGE_BYTES] =
    {0x53, [IMAGE_BYTES-1]=0x27};
#endif

int main(void)
{
    unsigned long row[2]={IMAGE_BYTES>4096 ? 500 : 3000,0};
#if IMAGE_BYTES
    unsigned long distance=(unsigned long)__builtin_thread_pointer()-(unsigned long)image;
    image[0]=0;
#endif
    unsigned long start=now();
    for (unsigned long i=0;i<row[0];i++) {
        void *tp=__npk_tls_create(NULL);
        if (!tp) return 2;
#if IMAGE_BYTES
        const unsigned char *copy=(const unsigned char *)((unsigned long)tp-distance);
        if (copy[0]!=0x53 || copy[IMAGE_BYTES-1]!=0x27) return 3;
#endif
        if (__npk_tls_release(tp)) return 4;
    }
    row[1]=now()-start;
    return write(1,row,sizeof row)!=sizeof row;
}
#else
static _Thread_local volatile int value=11;
/* Keep exactly one address lookup per iteration even when the system
   headers mark __errno_location const and GCC would hoist the call. */
static int *(*volatile location)(void)=__errno_location;

int main(void)
{
    unsigned long row[3]={10000000,0,0};
    unsigned long start=now();
    for (unsigned long i=0;i<row[0];i++) ++value;
    row[1]=now()-start;
    if (value!=11+(int)row[0]) return 5;
    errno=11;
    start=now();
    for (unsigned long i=0;i<row[0];i++) ++*location();
    row[2]=now()-start;
    if (errno!=value) return 6;
    return write(1,row,sizeof row)!=sizeof row;
}
#endif
