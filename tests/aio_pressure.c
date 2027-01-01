/* npklibc's worker limit is independent of the request limit. Force
   launch failure before creating any thread, then use every worker. */
#define _GNU_SOURCE
#include <aio.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"pressure line %d errno %d\n",__LINE__,errno); _Exit(1); } } while (0)

enum { LIMIT=64 };

int main(void) {
    struct aiocb jobs[LIMIT+1]={0};
    int f[LIMIT+1][2];
    char data[LIMIT+1];
    for (int i=0;i<=LIMIT;i++) {
        CHECK(!pipe(f[i]));
        jobs[i].aio_buf=data+i;
        jobs[i].aio_nbytes=1;
        jobs[i].aio_fildes=f[i][0];
        jobs[i].aio_sigevent.sigev_notify=SIGEV_NONE;
    }

    struct rlimit old,small;
    CHECK(!getrlimit(RLIMIT_AS,&old));
    small=old;
    small.rlim_cur=0;
    CHECK(!setrlimit(RLIMIT_AS,&small));
    for (int i=0;i<100;i++) CHECK(aio_read(jobs)==-1 && errno==EAGAIN);
    CHECK(!setrlimit(RLIMIT_AS,&old));

    for (int i=0;i<LIMIT;i++) CHECK(!aio_read(jobs+i));
    CHECK(aio_read(jobs+LIMIT)==-1 && errno==EAGAIN);
    for (int i=0;i<=LIMIT;i++) CHECK(write(f[i][1],"z",1)==1);
    for (int i=0;i<=LIMIT;i++) {
        if (i==LIMIT) CHECK(!aio_read(jobs+i));
        const struct aiocb *one[]={&jobs[i]};
        CHECK(!aio_suspend(one,1,NULL));
        CHECK(aio_return(jobs+i)==1 && data[i]=='z');
        CHECK(!close(f[i][0]) && !close(f[i][1]));
    }
    return 0;
}
