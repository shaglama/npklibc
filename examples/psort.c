/* Sort signed decimal arguments. Four C threads sort disjoint ranges,
   merge neighbors in pairs and then merge the two halves. */
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <threads.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

enum { WORKERS=4 };
static pthread_barrier_t phase;
static long *items, *scratch;
static size_t count;

static int compare(const void *a, const void *b)
{
    long x=*(const long *)a, y=*(const long *)b;
    return (x>y)-(x<y);
}

static void merge(long *out, const long *in, size_t lo, size_t mid, size_t hi)
{
    size_t a=lo,b=mid;
    for (size_t i=lo;i<hi;i++)
        out[i]=b==hi || (a<mid && in[a]<=in[b]) ? in[a++] : in[b++];
}

static void meet(void)
{
    int rc=pthread_barrier_wait(&phase);
    if (rc && rc!=PTHREAD_BARRIER_SERIAL_THREAD) _Exit(2);
}

static int sort_part(void *arg)
{
    size_t id=*(size_t *)arg;
    size_t lo=id*count/WORKERS, hi=(id+1)*count/WORKERS;
    qsort(items+lo,hi-lo,sizeof *items,compare);
    meet();
    if (id%2==0) merge(scratch,items,lo,hi,(id+2)*count/WORKERS);
    meet();
    if (id==0) merge(items,scratch,0,count/2,count);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc<=1) return 0;
    count=(size_t)argc-1;
    items=malloc(count*sizeof *items);
    scratch=malloc(count*sizeof *scratch);
    if (!items || !scratch) return 2;
    for (size_t i=0;i<count;i++) {
        char *end;
        errno=0;
        items[i]=strtol(argv[i+1],&end,10);
        if (errno || end==argv[i+1] || *end) return 1;
    }
    if (pthread_barrier_init(&phase,NULL,WORKERS)) return 2;
    size_t ids[WORKERS];
    thrd_t workers[WORKERS];
    for (size_t i=0;i<WORKERS;i++) {
        ids[i]=i;
        if (thrd_create(&workers[i],sort_part,ids+i)!=thrd_success) _Exit(2);
    }
    for (size_t i=0;i<WORKERS;i++)
        if (thrd_join(workers[i],NULL)!=thrd_success) _Exit(2);
    if (pthread_barrier_destroy(&phase)) return 2;
    for (size_t i=0;i<count;i++)
        if (printf("%ld%c",items[i],i+1==count ? '\n' : ' ')<0) return 2;
    free(scratch);
    free(items);
    return fflush(stdout)!=0 ? 2 : 0;
}
