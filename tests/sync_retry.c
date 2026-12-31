/* pthread_exit from a nested initializer must leave both controls usable. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) _Exit(__LINE__); } while (0)
static pthread_once_t a=PTHREAD_ONCE_INIT, b=PTHREAD_ONCE_INIT;
static int runs, complete;
static void stop(void)
{
    if (++runs==1) pthread_exit(&runs);
}
static void begin(void)
{
    CHECK(!pthread_once(&b,stop));
    complete++;
}
static void *first(void *unused)
{
    CHECK(!pthread_once(&a,begin));
    return unused;
}
int main(void)
{
    pthread_t t;
    void *out=NULL;
    CHECK(!pthread_create(&t,NULL,first,NULL));
    CHECK(!pthread_join(t,&out) && out==&runs && !complete);
    CHECK(!pthread_once(&a,begin));
    CHECK(!pthread_once(&b,stop));
    CHECK(!pthread_once(&a,begin));
    CHECK(runs==2 && complete==1);
    return 0;
}
