/* A pending cancellation must leave an immediately available token alone. */
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <semaphore.h>
#include <stdlib.h>
#include <time.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
static pthread_mutex_t gate=PTHREAD_MUTEX_INITIALIZER;
static sem_t s, ready;

static void *waiter(void *timed)
{
    CHECK(!sem_post(&ready));
    /* Locking the gate is not a cancellation point. The parent ensures
       a request is pending even when the token is already available. */
    CHECK(!pthread_mutex_lock(&gate));
    CHECK(!pthread_mutex_unlock(&gate));
    if (timed) {
        struct timespec end;
        CHECK(!clock_gettime(CLOCK_REALTIME,&end));
        end.tv_sec+=5;
        sem_timedwait(&s,&end);
    } else {
        sem_wait(&s);
    }
    return NULL;
}

int main(void)
{
    CHECK(!sem_init(&ready,0,0));
    for (int timed=0;timed<=1;timed++) {
        for (int tokens=0;tokens<=1;tokens++) {
            pthread_t t;
            CHECK(!sem_init(&s,0,tokens));
            CHECK(!pthread_mutex_lock(&gate));
            CHECK(!pthread_create(&t,NULL,waiter,timed ? &s : NULL));
            CHECK(!sem_wait(&ready));
            CHECK(!pthread_cancel(t));
            CHECK(!pthread_mutex_unlock(&gate));
            void *result;
            CHECK(!pthread_join(t,&result) && result==PTHREAD_CANCELED);
            int n;
            CHECK(!sem_getvalue(&s,&n) && n==tokens);
            CHECK(!sem_destroy(&s));
        }
    }
    CHECK(!sem_destroy(&ready) && !pthread_mutex_destroy(&gate));
    return 0;
}
