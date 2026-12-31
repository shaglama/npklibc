/* Each generation ends only after all workers have registered for the
   next one. Extra broadcasts deliberately leave the predicate false. */
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) _Exit(__LINE__); } while (0)
enum { N=8, ROUNDS=128, PASSES=3000 };
static pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t work=PTHREAD_COND_INITIALIZER, ack=PTHREAD_COND_INITIALIZER;
static int arrived, round_id, turn;

static void *worker(void *unused)
{
    CHECK(!pthread_mutex_lock(&m));
    for (int i=0;i<ROUNDS;i++) {
        CHECK(round_id==i);
        if (++arrived==N) CHECK(!pthread_cond_signal(&ack));
        while (round_id==i) CHECK(!pthread_cond_wait(&work,&m));
    }
    CHECK(!pthread_mutex_unlock(&m));
    return unused;
}

static void *relay(void *unused)
{
    for (int i=0;i<PASSES;i++) {
        CHECK(!pthread_mutex_lock(&m));
        while (!turn) CHECK(!pthread_cond_wait(&work,&m));
        turn=0;
        CHECK(!pthread_mutex_unlock(&m));
        CHECK(!pthread_cond_signal(&ack));
    }
    return unused;
}

int main(void)
{
    pthread_t t[N];
    for (int i=0;i<N;i++) CHECK(!pthread_create(t+i,NULL,worker,NULL));
    CHECK(!pthread_mutex_lock(&m));
    for (int i=0;i<ROUNDS;i++) {
        while (arrived<N) CHECK(!pthread_cond_wait(&ack,&m));
        CHECK(!pthread_cond_broadcast(&work));
        CHECK(!pthread_mutex_unlock(&m));
        CHECK(!pthread_mutex_lock(&m));
        arrived=0;
        round_id++;
        CHECK(!pthread_cond_broadcast(&work));
    }
    /* A woken worker must not need this object after destruction.
       The controller still owns the mutex all the workers need. */
    CHECK(!pthread_cond_destroy(&work));
    CHECK(!pthread_mutex_unlock(&m));
    for (int i=0;i<N;i++) CHECK(!pthread_join(t[i],NULL));
    CHECK(!pthread_cond_init(&work,NULL));
    CHECK(!pthread_create(t,NULL,relay,NULL));
    for (int i=0;i<PASSES;i++) {
        CHECK(!pthread_mutex_lock(&m));
        turn=1;
        CHECK(!pthread_cond_signal(&work));
        while (turn) CHECK(!pthread_cond_wait(&ack,&m));
        CHECK(!pthread_mutex_unlock(&m));
    }
    CHECK(!pthread_join(t[0],NULL));
    CHECK(!pthread_cond_destroy(&work) && !pthread_cond_destroy(&ack));
    return pthread_mutex_destroy(&m);
}
