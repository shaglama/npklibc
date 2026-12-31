/* Keep the timestamp conversion, name matching and kernel calls separate. */
#define _POSIX_C_SOURCE 200809L
#include <fnmatch.h>
#include <time.h>
#include <unistd.h>
#include "timer.h"

int main(void) {
    const unsigned long reps=100000;
    unsigned long row[5]={reps,0,0,0,0};
    struct tm t;
    time_t start = -2208988800L;
    unsigned long before=now();
    for (unsigned long i=0;i<reps;i++) {
        time_t stamp=start+(long)i*86400;
        if (!gmtime_r(&stamp,&t) || t.tm_wday!=(int)((i+1)%7)) return 1;
    }
    row[1]=now()-before;
    before=now();
    for (unsigned long i=0;i<reps;i++) {
        if (fnmatch("src/*.[ch]",i&1 ? "src/test.c" : "src/test.x",FNM_PATHNAME)!=(int)(!(i&1))) return 2;
    }
    row[2]=now()-before;
    struct timespec ts;
    before=now();
    for (unsigned long i=0;i<reps;i++)
        if (clock_gettime(CLOCK_MONOTONIC,&ts) || ts.tv_nsec<0 || ts.tv_nsec>=1000000000L) return 3;
    row[3]=now()-before;
    before=now();
    for (unsigned long i=0;i<reps;i++)
        if (getpid()<=0) return 4;
    row[4]=now()-before;
    return write(1,row,sizeof row)!=sizeof row;
}
