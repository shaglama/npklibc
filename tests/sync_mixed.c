/* Timeouts must be able to leave the middle of the queue. Contend
   with ordinary waiters, then deliver tokens while deadlines expire. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) _Exit(__LINE__); } while (0)
enum { WORKERS=8, TOKENS=512 };
static pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv=PTHREAD_COND_INITIALIZER, ack=PTHREAD_COND_INITIALIZER;
static int started, timeouts, sent, received, done;

static void *worker(void *timed)
{
    CHECK(!pthread_mutex_lock(&m));
    if (++started==WORKERS) CHECK(!pthread_cond_signal(&ack));
    for (;;) {
        while (!done && received==sent) {
            if (!timed) {
                CHECK(!pthread_cond_wait(&cv,&m));
            } else {
                struct timespec d;
                CHECK(!clock_gettime(CLOCK_REALTIME,&d));
                d.tv_nsec+=250000;
                if (d.tv_nsec>=1000000000) { d.tv_sec++; d.tv_nsec-=1000000000; }
                int rc=pthread_cond_timedwait(&cv,&m,&d);
                CHECK(!rc || rc==ETIMEDOUT);
                if (rc && ++timeouts==32) CHECK(!pthread_cond_signal(&ack));
            }
        }
        if (done) break;
        CHECK(received<sent);
        received++;
        CHECK(!pthread_cond_signal(&ack));
    }
    CHECK(!pthread_mutex_unlock(&m));
    return timed;
}

int main(void)
{
    pthread_t t[WORKERS];
    for (int i=0;i<WORKERS;i++)
        CHECK(!pthread_create(t+i,NULL,worker,i%2 ? &timeouts : NULL));
    CHECK(!pthread_mutex_lock(&m));
    while (started<WORKERS || timeouts<32) CHECK(!pthread_cond_wait(&ack,&m));
    for (int i=0;i<TOKENS;i++) {
        sent++;
        CHECK(!pthread_cond_signal(&cv));
        while (sent!=received) CHECK(!pthread_cond_wait(&ack,&m));
    }
    done=1;
    CHECK(!pthread_cond_broadcast(&cv) && !pthread_mutex_unlock(&m));
    for (int i=0;i<WORKERS;i++) CHECK(!pthread_join(t[i],NULL));
    CHECK(received==TOKENS && !pthread_cond_destroy(&ack));
    CHECK(!pthread_cond_destroy(&cv) && !pthread_mutex_destroy(&m));
    return 0;
}
