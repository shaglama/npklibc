#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <termios.h>
#include <unistd.h>
#include <sys/wait.h>
#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)

static int fds[2], go[2], action, ran;
static sem_t s;
static pthread_mutex_t robust;
static volatile sig_atomic_t hits;

static void interrupted(int sig) { hits+=sig==SIGINT; }
static void cleanup(void *unused)
{
    (void)unused;
    ran++;
}
static void *request(void *arg)
{
    (void)arg;
    pthread_cleanup_push(cleanup,NULL);
    CHECK(!pthread_mutex_lock(&robust));
    CHECK(!pthread_cancel(pthread_self()));
    CHECK(!sem_trywait(&s));
    CHECK(!sem_post(&s));
    if (action==0) {
        struct timespec end={0,0};
        sem_clockwait(&s,CLOCK_MONOTONIC,&end);
    } else if (action==1) {
        CHECK(!pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,NULL));
        CHECK(!pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS,NULL));
        pthread_setcancelstate(PTHREAD_CANCEL_ENABLE,NULL);
    } else {
        char ch;
        read(fds[0],&ch,1);
    }
    pthread_cleanup_pop(0);
    return NULL;
}

static void *shell(void *unused)
{
    (void)unused;
    /* A single shell with no grandchildren. The parent cancels after
       seeing the byte, then checks that no waitable child was left. */
    char cmd[80];
    CHECK(fds[1]<10 && go[0]<10);
    CHECK(snprintf(cmd,sizeof cmd,"printf S >&%d; read line <&%d",fds[1],go[0])>0);
    system(cmd);
    return NULL;
}

static void descriptors(void);

int main(void)
{
    int old=91;
    errno=EDOM;
    CHECK(pthread_setcancelstate(2,&old)==EINVAL && old==91);
    CHECK(pthread_setcanceltype(-1,&old)==EINVAL && old==91);
    CHECK(pthread_cancel(0)==ESRCH && pthread_kill(0,0)==ESRCH);
    CHECK(pthread_kill(pthread_self(),32)==EINVAL && errno==EDOM);
    sigset_t all;
    CHECK(!sigfillset(&all) && pthread_sigmask(-1,&all,NULL)==EINVAL && errno==EDOM);
    CHECK(sigaction(32,NULL,NULL)==-1 && errno==EINVAL);
    CHECK(!pipe(fds) && !pipe(go));
    CHECK(!fcntl(go[1],F_SETFD,FD_CLOEXEC));
    CHECK(!sem_init(&s,0,1));
    pthread_mutexattr_t attr;
    CHECK(!pthread_mutexattr_init(&attr) && !pthread_mutexattr_setrobust(&attr,PTHREAD_MUTEX_ROBUST));
    CHECK(!pthread_mutex_init(&robust,&attr));
    pthread_t t;
    void *v;
    CHECK(write(fds[1],"K",1)==1);
    for (action=0;action<3;action++) {
        CHECK(!pthread_create(&t,NULL,request,NULL));
        CHECK(!pthread_join(t,&v) && v==PTHREAD_CANCELED && ran==action+1);
        CHECK(pthread_mutex_lock(&robust)==EOWNERDEAD);
        CHECK(!pthread_mutex_consistent(&robust) && !pthread_mutex_unlock(&robust));
        int n;
        CHECK(!sem_getvalue(&s,&n) && n==1);
    }
    char ch;
    CHECK(read(fds[0],&ch,1)==1 && ch=='K');
    CHECK(!pthread_mutex_destroy(&robust) && !pthread_mutexattr_destroy(&attr) && !sem_destroy(&s));
    CHECK(signal(SIGINT,interrupted)!=SIG_ERR);
    CHECK(!pthread_create(&t,NULL,shell,NULL));
    CHECK(read(fds[0],&ch,1)==1 && ch=='S');
    CHECK(!pthread_cancel(t) && !pthread_join(t,&v) && v==PTHREAD_CANCELED);
    CHECK(waitpid(-1,NULL,WNOHANG)==-1 && errno==ECHILD);
    CHECK(!raise(SIGINT) && hits==1);
    descriptors();
    return 0;
}

/* No children remain and no other thread touches this file. Each
   cancellation must win before the syscall, even on an error path. */
static int file;
static char path[64];
static void *pending_io(void *arg)
{
    struct flock lock={.l_type=F_WRLCK,.l_whence=SEEK_SET};
    CHECK(!pthread_cancel(pthread_self()));
    CHECK(fcntl(file,F_GETFD)>=0);
    switch (*(int *)arg) {
    case 0: write(file,"Y",1); break;
    case 1: close(file); break;
    case 2: open(path,O_WRONLY|O_TRUNC); break;
    case 3: openat(AT_FDCWD,path,O_WRONLY|O_TRUNC); break;
    case 4: creat(path,0600); break;
    case 5: fcntl(file,F_SETLKW,&lock); break;
    case 6: fsync(file); break;
    case 7: fdatasync(file); break;
    case 8: tcdrain(file); break;
    case 9: wait(NULL); break;
    case 10: waitpid(-1,NULL,WNOHANG); break;
    }
    return NULL;
}
static void descriptors(void)
{
    FILE *f=tmpfile();
    CHECK(f && (file=fileno(f))>=0);
    CHECK(snprintf(path,sizeof path,"/proc/self/fd/%d",file)>0);
    CHECK(write(file,"X",1)==1);
    for (int i=0;i<=10;i++) {
        pthread_t t;
        void *v;
        CHECK(!pthread_create(&t,NULL,pending_io,&i));
        CHECK(!pthread_join(t,&v) && v==PTHREAD_CANCELED);
        CHECK(lseek(file,0,SEEK_END)==1);
    }
    CHECK(!fclose(f));
}
