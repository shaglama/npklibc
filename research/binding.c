/* Build one PIC function for each TLS model and call it through the PLT. */
#ifdef LIBRARY
_Thread_local volatile unsigned counter=7;
unsigned advance(void) { return ++counter; }
#else
#include <unistd.h>
#define NPK_BENCH_CLOCK_ID 3L
#include "timer.h"

extern unsigned advance(void);
int main(void)
{
    unsigned long sum=0;
    const unsigned long count=2000000;
    if (advance()!=8) return 2;
    unsigned long start=now();
    for (unsigned long i=0;i<count;i++) sum+=advance();
    unsigned long elapsed=now()-start;
    if (sum!=count*(count+17)/2) return 3;
    return write(1,&elapsed,sizeof elapsed)!=sizeof elapsed;
}
#endif
