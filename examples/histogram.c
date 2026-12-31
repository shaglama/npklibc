/* Count bytes on standard input. The reader and workers exchange
   buffers through a bounded queue. Only the reader uses stdio. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

enum { WORKERS=4, SLOTS=3 };
struct block { unsigned char data[8192]; ssize_t n; };
static struct block storage[SLOTS+WORKERS+1];
static struct block *queue[SLOTS];
static int head, used, done;
static pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t readable=PTHREAD_COND_INITIALIZER;
static pthread_cond_t writable=PTHREAD_COND_INITIALIZER;
struct worker { struct block *spare; unsigned long counts[256]; };

static void check(int rc)
{
    if (rc) _Exit(2);
}

/* Exchange a private buffer with the buffer at the front or back of
   the queue. The caller holds m. No copying or counting under the lock. */
static struct block *exchange(int slot, struct block *give)
{
    struct block *take=queue[slot];
    queue[slot]=give;
    return take;
}

static void *consume(void *arg)
{
    struct worker *w=arg;
    struct block *b=w->spare;
    for (;;) {
        check(pthread_mutex_lock(&m));
        while (!used && !done) check(pthread_cond_wait(&readable,&m));
        if (!used) {
            check(pthread_mutex_unlock(&m));
            return NULL;
        }
        b=exchange(head,b);
        head=(head+1)%SLOTS;
        used--;
        check(pthread_cond_signal(&writable));
        check(pthread_mutex_unlock(&m));
        for (ssize_t i=0;i<b->n;i++) w->counts[b->data[i]]++;
    }
}

int main(void)
{
    static struct worker workers[WORKERS];
    pthread_t threads[WORKERS];
    for (int i=0;i<SLOTS;i++) queue[i]=storage+i;
    for (int i=0;i<WORKERS;i++) {
        workers[i].spare=storage+SLOTS+i;
        check(pthread_create(threads+i,NULL,consume,workers+i));
    }
    struct block *b=storage+SLOTS+WORKERS;
    for (;;) {
        b->n=read(STDIN_FILENO,b->data,sizeof b->data);
        if (b->n<0 && errno==EINTR) continue;
        if (b->n<=0) break;
        check(pthread_mutex_lock(&m));
        while (used==SLOTS) check(pthread_cond_wait(&writable,&m));
        b=exchange((head+used)%SLOTS,b);
        used++;
        check(pthread_cond_signal(&readable));
        check(pthread_mutex_unlock(&m));
    }
    check(pthread_mutex_lock(&m));
    done=1;
    check(pthread_cond_broadcast(&readable));
    check(pthread_mutex_unlock(&m));
    for (int i=0;i<WORKERS;i++) check(pthread_join(threads[i],NULL));
    if (b->n<0) { fputs("histogram: read failed\n",stderr); return 1; }
    for (unsigned i=0;i<256;i++) {
        unsigned long total=0;
        for (int j=0;j<WORKERS;j++) total+=workers[j].counts[i];
        if (total && printf("%02x %lu\n",i,total)<0) return 1;
    }
    return fflush(stdout)!=0;
}
