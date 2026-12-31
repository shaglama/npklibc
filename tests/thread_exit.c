/* The initial thread may be joined. The last pthread_exit must still
   terminate the process normally, including its process-wide handlers. */
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdlib.h>
#include <unistd.h>

static pthread_t first;
static pthread_key_t key;
static int token;

static void note(char c)
{
    if (write(1,&c,1)!=1) _Exit(9);
}

static void final(void) { note('A'); }
static void release(void *value)
{
    if (value!=&token || pthread_getspecific(key)) _Exit(8);
    note(pthread_equal(pthread_self(),first) ? 'M' : 'W');
}

static void *wait_main(void *unused)
{
    (void)unused;
    void *value=NULL;
    if (pthread_join(first,&value) || value!=&token) _Exit(7);
    note('J');
    if (pthread_setspecific(key,&token)) _Exit(6);
    return NULL;
}

int main(int argc, char **argv)
{
    (void)argv;
    first=pthread_self();
    if (atexit(final) || pthread_key_create(&key,release) || pthread_setspecific(key,&token)) return 1;
    if (argc>1) {
        pthread_t t;
        if (pthread_create(&t,NULL,wait_main,NULL)) return 2;
    }
    pthread_exit(&token);
}
