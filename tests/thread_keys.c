#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <limits.h>
#include <stdlib.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
static int ready[2], proceed[2], calls, marker;
static pthread_key_t stale, fresh, repeat;
static void unexpected(void *arg) { (void)arg; _Exit(100); }

static void reset(void *arg)
{
    CHECK(!pthread_getspecific(repeat) && arg==&marker);
    /* The key table must be unlocked while destructors run. */
    pthread_key_t temp;
    CHECK(!pthread_key_create(&temp,NULL) && !pthread_key_delete(temp));
    calls++;
    CHECK(!pthread_setspecific(repeat,arg));
}

static void *hold(void *arg)
{
    char c;
    CHECK(!pthread_setspecific(stale,arg));
    CHECK(write(ready[1],"r",1)==1 && read(proceed[0],&c,1)==1);
    CHECK(pthread_getspecific(fresh)==NULL);
    CHECK(!pthread_setspecific(fresh,&marker) && pthread_getspecific(fresh)==&marker);
    CHECK(!pthread_setspecific(repeat,&marker));
    return arg;
}

int main(void)
{
    CHECK(!pipe(ready) && !pipe(proceed));
    CHECK(!pthread_key_create(&repeat,reset));
    CHECK(!pthread_key_create(&stale,unexpected));
    CHECK(!pthread_setspecific(stale,&calls));
    pthread_t th;
    CHECK(!pthread_create(&th,NULL,hold,&calls));
    char c;
    CHECK(read(ready[0],&c,1)==1);
    CHECK(!pthread_key_delete(stale));
    CHECK(!pthread_key_create(&fresh,NULL));
#ifdef NPK
    CHECK(stale==fresh);
#endif
    CHECK(!pthread_getspecific(fresh));
    CHECK(write(proceed[1],"g",1)==1);
    void *out=NULL;
    CHECK(!pthread_join(th,&out) && out==&calls);
    CHECK(calls==PTHREAD_DESTRUCTOR_ITERATIONS);
    CHECK(!pthread_key_delete(fresh) && !pthread_key_delete(repeat));
    return 0;
}
