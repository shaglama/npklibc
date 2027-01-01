#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <mqueue.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"queues line %d errno %d\n",__LINE__,errno); _Exit(1); } } while (0)

static sem_t seen;
static int callback;
static void note(union sigval v) { callback=v.sival_int; sem_post(&seen); }
static volatile sig_atomic_t signo, value, code;
static void report(int sig,siginfo_t *info,void *ctx) {
    (void)ctx;
    code=info->si_code;
    value=info->si_value.sival_int;
    signo=sig;
}
static void *reader(void *arg) {
    char buf[32];
    mq_receive(*(mqd_t *)arg,buf,sizeof buf,NULL);
    return arg;
}
int main(int argc,char **argv) {
    CHECK(argc==2);
    const char *name=argv[1];
    struct mq_attr attr={0},old={0};
    attr.mq_maxmsg=3; attr.mq_msgsize=32;
    int flags=O_RDWR|O_CREAT|O_EXCL;
    mqd_t q=mq_open(name,flags,0600,&attr);
    CHECK(q!=(mqd_t)-1);
    CHECK(mq_open(name,flags,0600,&attr)==(mqd_t)-1 && errno==EEXIST);
    CHECK(!mq_getattr(q,&old) && old.mq_msgsize==32 && old.mq_maxmsg==3 && !old.mq_curmsgs);
    char buf[33]={0};
    unsigned prio=0;
    struct timespec past={1,0};
    CHECK(mq_timedreceive(q,buf,sizeof buf,NULL,&past)<0 && errno==ETIMEDOUT);
    CHECK(mq_send(q,buf,33,0)<0 && errno==EMSGSIZE);
    CHECK(mq_send(q,buf,1,32768)<0 && errno==EINVAL);
    attr.mq_flags=O_NONBLOCK;
    CHECK(!mq_setattr(q,&attr,&old) && !(old.mq_flags&O_NONBLOCK));
    CHECK(mq_receive(q,buf,32,NULL)<0 && errno==EAGAIN);
    attr.mq_flags=0;
    CHECK(!mq_setattr(q,&attr,&old) && (old.mq_flags&O_NONBLOCK));
    pid_t pid=fork();
    CHECK(pid>=0);
    if (!pid) {
        CHECK(!mq_close(q));
        mqd_t sender=mq_open(name,O_WRONLY);
        CHECK(sender!=(mqd_t)-1);
        CHECK(!mq_send(sender,"low",3,1) && !mq_send(sender,"a\0b",3,9));
        CHECK(!mq_timedsend(sender,"z",1,9,&past));
        CHECK(mq_timedsend(sender,"late",4,5,&past)<0 && errno==ETIMEDOUT);
        CHECK(!mq_close(sender));
        _Exit(0);
    }
    int st;
    CHECK(waitpid(pid,&st,0)==pid && !st);
    CHECK(!mq_getattr(q,&old) && old.mq_curmsgs==3);
    CHECK(mq_receive(q,buf,3,NULL)<0 && errno==EMSGSIZE);
    CHECK(mq_timedreceive(q,buf,32,&prio,&past)==3 && prio==9 && !memcmp(buf,"a\0b",3));
    CHECK(mq_receive(q,buf,32,NULL)==1 && buf[0]=='z');
    CHECK(mq_receive(q,buf,32,&prio)==3 && prio==1 && !memcmp(buf,"low",3));
    struct sigaction sa={0};
    sa.sa_flags=SA_SIGINFO;
    sa.sa_sigaction=report;
    CHECK(!sigemptyset(&sa.sa_mask) && !sigaction(SIGUSR1,&sa,NULL));
    struct sigevent ev={0};
    ev.sigev_notify=SIGEV_SIGNAL; ev.sigev_signo=SIGUSR1; ev.sigev_value.sival_int=61;
    CHECK(!mq_notify(q,&ev));
    CHECK(mq_notify(q,&ev)<0 && errno==EBUSY);
    CHECK(!mq_send(q,"",0,2) && mq_receive(q,buf,32,&prio)==0 && prio==2);
    CHECK(signo==SIGUSR1 && value==61 && code==SI_MESGQ);
    ev.sigev_notify=SIGEV_NONE;
    CHECK(!mq_notify(q,&ev) && !mq_notify(q,NULL));
    CHECK(!sem_init(&seen,0,0));
    ev.sigev_notify=SIGEV_THREAD;
    ev.sigev_notify_function=note;
    ev.sigev_value.sival_int=77;
    CHECK(!mq_notify(q,&ev) && !mq_notify(q,NULL));
    CHECK(!mq_notify(q,&ev));
    ev.sigev_value.sival_int=91;
    CHECK(!mq_send(q,"w",1,1));
    struct timespec until;
    CHECK(!clock_gettime(CLOCK_REALTIME,&until));
    until.tv_sec+=5;
    CHECK(!sem_timedwait(&seen,&until) && callback==77);
    CHECK(mq_receive(q,buf,32,NULL)==1 && !sem_destroy(&seen));
    pthread_t thread;
    void *result;
    CHECK(!pthread_create(&thread,NULL,reader,&q));
    CHECK(!pthread_cancel(thread) && !pthread_join(thread,&result) && result==PTHREAD_CANCELED);
    CHECK(!mq_unlink(name));
    CHECK(mq_open(name,O_RDONLY)==(mqd_t)-1 && errno==ENOENT);
    mqd_t fresh=mq_open(name,flags,0600,&attr);
    CHECK(fresh!=(mqd_t)-1 && !mq_send(q,"old",3,2));
    CHECK(!mq_getattr(fresh,&old) && !old.mq_curmsgs);
    CHECK(!mq_unlink(name) && !mq_close(fresh) && !mq_close(q));
#ifdef NPK
    CHECK(sysconf(_SC_MQ_PRIO_MAX)==MQ_PRIO_MAX && MQ_PRIO_MAX==32768);
    CHECK(mq_open("no-slash",O_RDONLY)==(mqd_t)-1 && errno==EINVAL);
    attr.mq_maxmsg=0;
    CHECK(mq_open(name,flags,0600,&attr)==(mqd_t)-1 && errno==EINVAL);
    struct rlimit lim={0,0};
    CHECK(!setrlimit(RLIMIT_MSGQUEUE,&lim));
    attr.mq_maxmsg=3;
    CHECK(mq_open(name,flags,0600,&attr)==(mqd_t)-1 && errno==EMFILE);
#endif
    printf("FIFO 9 9 1 signal %d callback %d\n",(int)value,callback);
    return 0;
}
