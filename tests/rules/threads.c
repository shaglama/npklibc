/* Cancellation, signals to threads that are ending, exit and mixed atomics. */
#include "check.h"
#include <aio.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <signal.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static void pause_ms(int n)
{
    struct timespec t = {n / 1000, n % 1000 * 1000000L};
    while (nanosleep(&t, &t) && errno == EINTR) { }
}

static int ends[2];
static sem_t sem;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
static pthread_t sleeper;
static _Atomic int inside;
static void slow_handler(int s)
{
    (void)s;
    inside = 1;
    for (double end = now() + 0.1; now() < end;) { }
}
static void unlock(void *p) { pthread_mutex_unlock(p); }
static void *in_read(void *p) { char c; CHECK(read(ends[0], &c, 1) != 1); return p; }
static void *in_sem(void *p) { sem_wait(&sem); return p; }
static void *in_cond(void *p)
{
    pthread_mutex_lock(&mutex);
    pthread_cleanup_push(unlock, &mutex);
    while (!p) { pthread_cond_wait(&cond, &mutex); }
    pthread_cleanup_pop(1);
    return p;
}
static void *in_join(void *p) { pthread_join(sleeper, 0); return p; }
static void *in_pause(void *p) { while (!p) { pause(); } return p; }

/* A request that arrives while a handler runs over a blocked call must act
   once the handler returns, even if the kernel restarts the call. */
static void nested_cancel(void)
{
    void *(*calls[])(void *) = {in_read, in_sem, in_cond, in_join};
    struct sigaction action = {0};
    action.sa_handler = slow_handler;
    action.sa_flags = SA_RESTART;
    CHECK(!sigaction(SIGUSR1, &action, 0) && !pipe(ends) && !sem_init(&sem, 0, 0));
    CHECK(!pthread_create(&sleeper, 0, in_pause, 0));
    for (int i = 0; i < 4; i++) {
        pthread_t t;
        void *result;
        inside = 0;
        CHECK(!pthread_create(&t, 0, calls[i], 0));
        pause_ms(30);
        CHECK(!pthread_kill(t, SIGUSR1));
        while (!inside) { sched_yield(); }
        CHECK(!pthread_cancel(t));
        CHECK(!pthread_join(t, &result) && result == PTHREAD_CANCELED);
    }
    CHECK(!pthread_cancel(sleeper) && !pthread_join(sleeper, 0));
}

static pthread_t self, peer;
static _Atomic int to_peer, ticks;
static void kill_from_handler(int s) { (void)s; pthread_kill(to_peer ? peer : self, 0); ticks++; }
static void *nothing(void *p) { return p; }

/* pthread_kill is safe in a handler that interrupts any thread function. */
static void kill_in_handler(void)
{
    struct sigaction action = {0};
    struct itimerval every = {{0, 100}, {0, 100}}, off = {{0, 0}, {0, 0}};
    action.sa_handler = kill_from_handler;
    action.sa_flags = SA_RESTART;
    self = pthread_self();
    CHECK(!pthread_create(&peer, 0, in_pause, 0) && !sigaction(SIGALRM, &action, 0));
    CHECK(!setitimer(ITIMER_REAL, &every, 0));
    for (int mode = 0; mode < 3; mode++) {
        to_peer = mode == 2;
        for (double end = now() + 0.3; now() < end;) {
            if (!mode) { CHECK(!pthread_kill(peer, 0)); continue; }
            pthread_t t;
            CHECK(!pthread_create(&t, 0, nothing, 0) && !pthread_join(t, 0));
        }
    }
    CHECK(!setitimer(ITIMER_REAL, &off, 0) && ticks > 10);
    signal(SIGALRM, SIG_DFL);
    alarm(60);  /* the interval timer replaced the limit set in main */
    CHECK(!pthread_cancel(peer) && !pthread_join(peer, 0));
}

static sem_t ready;
static _Atomic int delivered;
static pthread_key_t key;
static void deliver(int s) { (void)s; delivered = 1; }
static void await_signal(void *p)
{
    (void)p;
    sem_post(&ready);
    for (int i = 0; i < 5000 && !delivered; i++) { pause_ms(1); }
}
static void *ends_in_cleanup(void *p)
{
    pthread_cleanup_push(await_signal, 0);
    if (!p) { pthread_exit(0); }
    pthread_cleanup_pop(0);
    return p;
}
static void *ends_in_destructor(void *p) { pthread_setspecific(key, &key); return p; }

/* A thread stays a valid target while its cleanup code runs. */
static void signal_while_ending(void)
{
    signal(SIGUSR2, deliver);
    CHECK(!sem_init(&ready, 0, 0) && !pthread_key_create(&key, await_signal));
    for (int i = 0; i < 2; i++) {
        pthread_t t;
        int policy;
        struct sched_param param;
        delivered = 0;
        CHECK(!pthread_create(&t, 0, i ? ends_in_destructor : ends_in_cleanup, 0));
        while (sem_wait(&ready)) { CHECK(errno == EINTR); }
        CHECK(!pthread_kill(t, SIGUSR2) && !pthread_getschedparam(t, &policy, &param));
        CHECK(!pthread_join(t, 0) && delivered);
    }
    CHECK(!pthread_key_delete(key));
}

#ifdef CHECK_NPK
static _Alignas(8) unsigned long word;
static _Atomic int finished;
extern _Bool any_compare(size_t, void *, void *, const void *, int, int) __asm__("__atomic_compare_exchange");
extern void any_store(size_t, void *, void *, int) __asm__("__atomic_store");
static void *by_library(void *p)
{
    for (int i = 0; i < 300000; i++) {
        unsigned long old = __atomic_load_n(&word, 5), next;
        do { next = old + 1; } while (!any_compare(8, &word, &old, &next, 5, 5));
    }
    return p;
}
static void *by_instruction(void *p)
{
    for (int i = 0; i < 300000; i++) { __atomic_fetch_add(&word, 1, 5); }
    return p;
}
static void *store_both(void *p)
{
    unsigned long zero = 0, ones = ~0ul;
    while (!finished) { any_store(8, &word, &zero, 5); any_store(8, &word, &ones, 5); }
    return p;
}
#endif

/* A lock-free object is shared by library calls and inline instructions. */
static void mixed_atomics(void)
{
#ifdef CHECK_NPK  /* elsewhere these calls live in libatomic */
    pthread_t a, b;
    CHECK(!pthread_create(&a, 0, by_library, 0) && !pthread_create(&b, 0, by_instruction, 0));
    CHECK(!pthread_join(a, 0) && !pthread_join(b, 0) && word == 600000);
    word = 0;
    CHECK(!pthread_create(&a, 0, store_both, 0));
    for (int i = 0; i < 300000; i++) {
        unsigned long v = __atomic_load_n(&word, 5);
        CHECK(!v || v == ~0ul);
    }
    finished = 1;
    CHECK(!pthread_join(a, 0));
#endif
}

/* Thousands of finished threads must not make each join scan them all. */
static void many_joins(void)
{
    enum { COUNT = 3000 };
    static pthread_t t[COUNT];
    pthread_attr_t small;
    int made = 0;
    CHECK(!pthread_attr_init(&small) && !pthread_attr_setstacksize(&small, 32768));
    while (made < COUNT && !pthread_create(&t[made], &small, nothing, (void *)(long)made)) { made++; }
    CHECK(made > 100);
    for (int i = 0; i < made; i++) {
        void *r;
        CHECK(!pthread_join(t[i], &r) && r == (void *)(long)i);
    }
}

#ifdef CHECK_NPK
/* The queue is bounded here. A full one is EAGAIN, not an I/O error. */
static void full_queue(void)
{
    static struct aiocb block[300];
    static char byte[300];
    struct aiocb *list[300];
    int p[2];
    CHECK(!pipe(p));
    for (int i = 0; i < 300; i++) {
        block[i].aio_fildes = p[0];
        block[i].aio_buf = byte + i;
        block[i].aio_nbytes = 1;
        block[i].aio_lio_opcode = LIO_READ;
        block[i].aio_sigevent.sigev_notify = SIGEV_NONE;
        list[i] = block + i;
    }
    CHECK(!lio_listio(LIO_NOWAIT, list, 250, 0));
    errno = 0;
    CHECK(lio_listio(LIO_NOWAIT, list + 250, 20, 0) == -1 && errno == EAGAIN);
    CHECK(aio_error(&block[269]) == EAGAIN);
}
#endif

#ifndef CHECK_GLIBC
static void *say(void *p) { CHECK(write(1, "w", 1) == 1); return p; }
static void last_handler(void) { CHECK(write(1, "l", 1) == 1); }
static void joining_handler(void)
{
    pthread_t t;
    CHECK(!pthread_create(&t, 0, say, 0) && !pthread_join(t, 0) && write(1, "j", 1) == 1);
}

/* The exit that follows the last pthread_exit can itself use threads. */
static void threads_at_exit(void)
{
    int p[2], status;
    char order[8] = "";
    fflush(stdout);
    CHECK(!pipe(p));
    pid_t pid = fork();
    if (!pid) {
        dup2(p[1], 1);
        atexit(last_handler);
        atexit(joining_handler);
        pthread_exit(0);
    }
    close(p[1]);
    CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && !WEXITSTATUS(status));
    CHECK(read(p[0], order, 7) == 3 && !strcmp(order, "wjl"));
}
#endif

int main(void)
{
    alarm(60);
#ifdef CHECK_GLIBC
    (void)nested_cancel;  /* loses a request that arrives over read */
#else
    threads_at_exit();
    nested_cancel();
#endif
    kill_in_handler();
    signal_while_ending();
    mixed_atomics();
    many_joins();
#ifdef CHECK_NPK
    full_queue();
#endif
    FINISH("threads");
}
