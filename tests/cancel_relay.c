/* npklibc-specific waiter state and fork registration limits. */
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <sched.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
static sem_t token, ready;
static pthread_cond_t c=PTHREAD_COND_INITIALIZER;
static pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
static int use_cond, prepare, parent, child;
static void release(void *unused) { (void)unused; CHECK(!pthread_mutex_unlock(&m)); }
static void *work(void *v)
{
    if (use_cond) {
        CHECK(!pthread_mutex_lock(&m));
        pthread_cleanup_push(release,NULL);
        CHECK(!sem_post(&ready));
        CHECK(!pthread_cond_wait(&c,&m));
        pthread_cleanup_pop(1);
    } else {
        CHECK(!sem_post(&ready));
        CHECK(!sem_wait(&token));
    }
    return v;
}
static void later(void) { parent++; }
static void before(void) { prepare++; if (prepare==1) CHECK(!pthread_atfork(NULL,later,NULL)); }
static void after(void) { child++; }
int main(void)
{
    CHECK(!sem_init(&ready,0,0) && !sem_init(&token,0,0));
    for (use_cond=0;use_cond<2;use_cond++) for (int i=0;i<64;i++) {
        pthread_t t[2];
        void *v;
        for (int j=0;j<2;j++) {
            CHECK(!pthread_create(t+j,NULL,work,&token));
            CHECK(!sem_wait(&ready));
        }
        /* Establish two registered waiters before canceling either.
           A single signal or token must reach the surviving peer. */
        if (use_cond) CHECK(!pthread_mutex_lock(&m));
        else while ((__atomic_load_n(&token.__state,__ATOMIC_ACQUIRE)>>32)!=2) sched_yield();
        CHECK(!pthread_cancel(t[i%2]));
        if (use_cond) {
            CHECK(!pthread_cond_signal(&c));
            CHECK(!pthread_mutex_unlock(&m));
        } else CHECK(!sem_post(&token));
        CHECK(!pthread_join(t[i%2],&v) && v==PTHREAD_CANCELED);
        CHECK(!pthread_join(t[1-i%2],&v) && v==&token);
    }
    CHECK(!token.__state && !sem_destroy(&token) && !sem_destroy(&ready));
    CHECK(!pthread_cond_destroy(&c) && !pthread_mutex_destroy(&m));
    /* A registration from prepare applies only to subsequent forks. */
    CHECK(!pthread_atfork(before,NULL,after));
    for (int i=0;i<2;i++) {
        pid_t pid=fork();
        CHECK(pid>=0);
        if (!pid) _exit(prepare==i+1 && child==1 && parent==0 ? 0:1);
        int status;
        CHECK(waitpid(pid,&status,0)==pid && !status && prepare==i+1 && parent==i && child==0);
    }
    for (int i=2;i<128;i++) CHECK(!pthread_atfork(NULL,NULL,NULL));
    CHECK(pthread_atfork(NULL,NULL,NULL)==ENOMEM);
    return 0;
}
