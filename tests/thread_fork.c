/* Fork from a worker while another thread is alive. */
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) _exit(__LINE__); } while (0)
static volatile sig_atomic_t sequence;
static sem_t ready,delivered;
static pthread_t initial;
static void a(void) { sequence=sequence*10+1; }
static void b(void) { sequence=sequence*10+2; }
static void c(void) { sequence=sequence*10+3; }
static void d(void) { sequence=sequence*10+4; }
static void e(void) { sequence=sequence*10+5; }
static void f(void) { sequence=sequence*10+6; }

static void handler(int sig)
{
    if (sig==SIGUSR1) sem_post(&delivered);
}

static void *forker(void *arg)
{
    (void)arg;
    sigset_t mask;
    CHECK(!sigemptyset(&mask) && !sigaddset(&mask,SIGUSR1));
    CHECK(!pthread_sigmask(SIG_UNBLOCK,&mask,NULL));
    CHECK(!sem_post(&ready));
    CHECK(!sem_wait(&delivered));
    pthread_t id=pthread_self();
    pid_t pid=fork();
    CHECK(pid>=0);
    if (!pid) {
        CHECK(sequence==4136 && pthread_equal(pthread_self(),id));
#ifdef NPK
        CHECK(pthread_kill(initial,0)==ESRCH);
        CHECK(!pthread_kill(id,SIGUSR1) && !sem_trywait(&delivered));
#endif
        _exit(0);
    }
    int status;
    CHECK(waitpid(pid,&status,0)==pid && WIFEXITED(status) && !WEXITSTATUS(status));
    CHECK(sequence==4125);
    return NULL;
}

int main(void)
{
    CHECK(!pthread_atfork(a,b,c));
    CHECK(!pthread_atfork(d,e,f));
    initial=pthread_self();
    CHECK(!sem_init(&ready,0,0) && !sem_init(&delivered,0,0));
    CHECK(signal(SIGUSR1,handler)!=SIG_ERR);
    sigset_t mask;
    CHECK(!sigemptyset(&mask) && !sigaddset(&mask,SIGUSR1));
    CHECK(!pthread_sigmask(SIG_BLOCK,&mask,NULL));
    pthread_t t;
    CHECK(!pthread_create(&t,NULL,forker,NULL));
    CHECK(!sem_wait(&ready));
    errno=EDOM;
    CHECK(!pthread_kill(t,0) && !pthread_kill(t,SIGUSR1) && errno==EDOM);
    CHECK(!pthread_join(t,NULL));
    CHECK(sequence==4125 && !sem_destroy(&ready) && !sem_destroy(&delivered));
    return 0;
}
