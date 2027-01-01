/* Build the same PIC module and client for all three loaders. */
#ifdef LIBRARY
_Thread_local volatile unsigned badge=7;
int counter=41;
unsigned bump(void) { return ++badge; }
#else
#include <dlfcn.h>
#include <unistd.h>
#define NPK_BENCH_CLOCK_ID 3L
#include "timer.h"

int main(int argc, char **argv)
{
    if (argc!=2) return 1;
    unsigned long times[4]={0};
    unsigned long start, sum=0;
    unsigned long n=100000;
    void *h=dlopen("sample.so",RTLD_NOW);
    if (!h) return 2;
    int *p=dlsym(h,"counter");
    unsigned (*f)(void)=(unsigned (*)(void))dlsym(h,"bump");
    if (!p || *p!=41 || !f || f()!=8) return 3;

    start=now();
    for (unsigned long i=0;i<n;i++) {
        if (dlsym(h,"counter")!=p) return 4;
    }
    times[0]=now()-start;

    start=now();
    for (unsigned long i=0;i<n;i++) {
        void *again=dlopen("sample.so",RTLD_NOW);
        if (again!=h || dlclose(again)) return 5;
    }
    times[1]=now()-start;

    start=now();
    for (unsigned long i=0;i<20*n;i++) sum+=f();
    times[2]=now()-start;
    if (sum!=20*n*(20*n+17)/2 || dlclose(h)) return 6;

    /* Only compare reload when final close actually discards the image. */
    if (argv[1][0]=='r') {
        start=now();
        for (unsigned long i=0;i<500;i++) {
            h=dlopen("sample.so",RTLD_NOW);
            if (!h) return 7;
            p=dlsym(h,"counter");
            if (!p || ++*p!=42 || dlclose(h)) return 8;
        }
        times[3]=now()-start;
    }
    return write(1,times,sizeof times)!=sizeof times;
}
#endif
