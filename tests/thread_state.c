/* npklibc extensions and state under concurrent fork and signal delivery. */
#define _GNU_SOURCE
#include <errno.h>
#include <locale.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>
#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
static pthread_barrier_t barrier;
static sem_t signals;
static atomic_int stop,progress;
static int exits;
static void final(void) { CHECK(exits==24); }
static void handler(void) { exits++; }
static void one(int sig) { if (sig==SIGUSR2) sem_post(&signals); }
static void two(int sig) { if (sig==SIGUSR2) sem_post(&signals); }
static void meet(void)
{
    int rc=pthread_barrier_wait(&barrier);
    CHECK(rc==0 || rc==PTHREAD_BARRIER_SERIAL_THREAD);
}

static void *busy(void *arg)
{
    int index=*(int *)arg;
    time_t day=index*86400;
    char data[]="x:a:b";
    data[2]+=(char)index;
    struct tm *tm=gmtime(&day);
    CHECK(tm && strtok(data,":")==data);
    wchar_t wc;
    CHECK(mbrtowc(&wc,"\xc2",1,NULL)==(size_t)-2);
    meet();
    CHECK(tm->tm_mday==index+1 && strtok(NULL,":")==data+2);
    CHECK(mbrtowc(&wc,"\xa2",1,NULL)==1 && wc==162);
    for (int i=0;i<8;i++) CHECK(!atexit(handler));
    while (!atomic_load(&stop)) {
        size_t n=1024+(rand()%8192);
        void *p=malloc(n);
        CHECK(p);
        memset(p,index,n);
        CHECK(signal(SIGUSR2,index ? one : two)!=SIG_ERR);
        if (index==0) {
            CHECK(!setenv("NPK_PRESSURE","1",1) && !unsetenv("NPK_PRESSURE"));
        } else if (index==1) {
            FILE *f=tmpfile();
            CHECK(f && fputs("work",f)>=0 && !fclose(f));
        } else {
            CHECK(!fflush(NULL));
        }
        free(p);
        atomic_fetch_add(&progress,1);
        sched_yield();
    }
    return NULL;
}

int main(void)
{
    CHECK(!atexit(final) && setlocale(LC_ALL,"C.UTF-8"));
    CHECK(!pthread_barrier_init(&barrier,NULL,4) && !sem_init(&signals,0,0));
    CHECK(signal(SIGUSR2,one)!=SIG_ERR);
    int ids[3]={0,1,2};
    pthread_t workers[3];
    for (int i=0;i<3;i++) CHECK(!pthread_create(workers+i,NULL,busy,ids+i));
    meet();
    while (atomic_load(&progress)<16) sched_yield();
    for (int i=0;i<48;i++) {
        CHECK(!pthread_kill(workers[i%3],SIGUSR2));
        CHECK(!sem_wait(&signals));
        if (i%6==0) {
            pid_t pid=fork();
            CHECK(pid>=0);
            if (!pid) {
                /* Only the caller remains. Probe private state in the
                   child before immediate exit, without inherited I/O. */
                CHECK(pthread_kill(workers[0],0)==ESRCH);
                CHECK(!pthread_kill(pthread_self(),SIGUSR2));
                CHECK(!sem_trywait(&signals));
                _exit(0);
            }
            int status;
            CHECK(waitpid(pid,&status,0)==pid && WIFEXITED(status) && !WEXITSTATUS(status));
        }
    }
    atomic_store(&stop,1);
    for (int i=0;i<3;i++) CHECK(!pthread_join(workers[i],NULL));
    CHECK(!pthread_barrier_destroy(&barrier) && !sem_destroy(&signals));
    return 0;
}
