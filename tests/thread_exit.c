/* The initial thread may be joined. The last pthread_exit must still
   terminate the process normally, including its process-wide handlers. */
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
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

/* Two threads call exit. The second one waits, so the slow handlers of the
   first finish and only the status of the first counts. A child forked from
   another thread in the meantime is a process of its own and can exit. */
static pthread_barrier_t started;
static int child_status = -1;
static void slow(void)
{
    pthread_barrier_wait(&started);
    struct timespec t = {0, 20000000};
    do nanosleep(&t, NULL); while (__atomic_load_n(&child_status, __ATOMIC_ACQUIRE) == -1);
    nanosleep(&t, NULL);
    note('S');
}
static void last(void) { note(child_status == 7 ? 'C' : 'c'); }
static void *second_exit(void *arg)
{
    (void)arg;
    pthread_barrier_wait(&started);
    pid_t child = fork();
    if (!child) _Exit(0);
    int status;
    if (child < 0 || waitpid(child, &status, 0) != child || status) _Exit(5);
    child = fork();
    if (!child) {
        if (close(1) || open("/dev/null", O_WRONLY) != 1) _Exit(4);
        exit(7);
    }
    if (child < 0 || waitpid(child, &status, 0) != child || !WIFEXITED(status)) _Exit(5);
    __atomic_store_n(&child_status, WEXITSTATUS(status), __ATOMIC_RELEASE);
    exit(3);
}

int main(int argc, char **argv)
{
    first=pthread_self();
    if (argc>1 && argv[1][0]=='x') {
        pthread_t t;
        if (atexit(last) || atexit(slow) || pthread_barrier_init(&started,NULL,2) || pthread_create(&t,NULL,second_exit,NULL)) return 1;
        return 42;
    }
    if (atexit(final) || pthread_key_create(&key,release) || pthread_setspecific(key,&token)) return 1;
    if (argc>1) {
        pthread_t t;
        if (pthread_create(&t,NULL,wait_main,NULL)) return 2;
    }
    pthread_exit(&token);
}
