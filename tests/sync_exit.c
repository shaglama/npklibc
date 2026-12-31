/* Private robust mutexes. Check normal return, pthread_exit, recovery
   and abandonment. A waiter can lose its mutex owner during a cond wait. */
#define _GNU_SOURCE
#include <pthread.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) _Exit(__LINE__); } while (0)
static pthread_mutex_t first, second, third;
static pthread_cond_t cv=PTHREAD_COND_INITIALIZER;
static int generation;

static void *leave(void *unused)
{
    (void)unused;
    CHECK(!pthread_mutex_lock(&first) && !pthread_mutex_lock(&second));
    CHECK(!pthread_mutex_lock(&third) && !pthread_mutex_unlock(&second));
    CHECK(!pthread_mutex_trylock(&first));
    return NULL;
}

static void *again(void *unused)
{
    (void)unused;
    CHECK(pthread_mutex_lock(&third)==EOWNERDEAD);
    pthread_exit(NULL);
}

static void *signal_and_exit(void *arg)
{
    CHECK(!pthread_mutex_lock(&second));
    generation=1;
    CHECK(!pthread_cond_signal(&cv));
    return arg;
}

int main(void)
{
    pthread_t t;
    pthread_mutexattr_t a;
    int v;
    CHECK(!pthread_mutexattr_init(&a));
    CHECK(!pthread_mutexattr_setrobust(&a,PTHREAD_MUTEX_ROBUST));
    CHECK(!pthread_mutexattr_getrobust(&a,&v) && v==PTHREAD_MUTEX_ROBUST);
    CHECK(!pthread_mutex_init(&second,&a) && !pthread_mutex_init(&third,&a));
    CHECK(!pthread_mutexattr_settype(&a,PTHREAD_MUTEX_RECURSIVE));
    CHECK(!pthread_mutex_init(&first,&a) && !pthread_mutexattr_destroy(&a));
    CHECK(!pthread_create(&t,NULL,leave,NULL) && !pthread_join(t,NULL));
    CHECK(pthread_mutex_trylock(&first)==EOWNERDEAD);
    CHECK(!pthread_mutex_consistent(&first));
    CHECK(!pthread_mutex_unlock(&first));
    CHECK(!pthread_mutex_lock(&first) && !pthread_mutex_unlock(&first));
    CHECK(!pthread_create(&t,NULL,again,NULL) && !pthread_join(t,NULL));
    CHECK(pthread_mutex_lock(&third)==EOWNERDEAD);
    CHECK(!pthread_mutex_unlock(&third));
    CHECK(pthread_mutex_lock(&third)==ENOTRECOVERABLE);
    CHECK(!pthread_mutex_lock(&second));
    CHECK(!pthread_create(&t,NULL,signal_and_exit,NULL));
    int rc=0;
    while (!generation && !rc) rc=pthread_cond_wait(&cv,&second);
    CHECK(rc==EOWNERDEAD && generation);
    CHECK(!pthread_mutex_consistent(&second));
    CHECK(!pthread_mutex_unlock(&second) && !pthread_join(t,NULL));
    CHECK(!pthread_mutex_destroy(&first) && !pthread_mutex_destroy(&second));
    CHECK(!pthread_mutex_destroy(&third) && !pthread_cond_destroy(&cv));
    return 0;
}
