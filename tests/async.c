#define _GNU_SOURCE
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"async line %d errno %d\n",__LINE__,errno); _Exit(1); } } while (0)

static void init(struct aiocb *c,int file,void *buf,size_t n,off_t offset,int op) {
    memset(c,0,sizeof *c);
    c->aio_fildes=file; c->aio_buf=buf; c->aio_nbytes=n;
    c->aio_offset=offset; c->aio_lio_opcode=op;
    c->aio_sigevent.sigev_notify=SIGEV_NONE;
}

static ssize_t finish(struct aiocb *c) {
    const struct aiocb *set[]={NULL,c};
    struct timespec wait={8,0};
    while (aio_error(c)==EINPROGRESS) {
        int r=aio_suspend(set,2,&wait);
        CHECK(!r || errno==EINTR);
    }
    CHECK(aio_error(c)==0);
    return aio_return(c);
}

static sem_t seen;
static int value;
static void note(union sigval v) { value=v.sival_int; sem_post(&seen); }
static void notified(int v) {
    struct timespec until;
    CHECK(!clock_gettime(CLOCK_REALTIME,&until));
    until.tv_sec+=8;
    CHECK(!sem_timedwait(&seen,&until) && value==v);
    CHECK(sem_trywait(&seen)<0 && errno==EAGAIN);
}

#ifdef NPK
static volatile sig_atomic_t delivered;
static void handler(int sig,siginfo_t *info,void *ctx) {
    (void)ctx;
    if (sig==SIGUSR1 && info->si_code==SI_ASYNCIO) delivered=info->si_value.sival_int;
    sem_post(&seen);
}
static void *suspend_reader(void *arg) {
    const struct aiocb *set[]={arg};
    aio_suspend(set,1,NULL);
    return arg;
}
static void blocked(int file) {
    int f[2];
    CHECK(!pipe(f));
    char data[3]={0};
    struct aiocb a,b,c;
    init(&a,f[0],data,1,0,LIO_READ);
    init(&b,f[0],data+1,1,0,LIO_READ);
    init(&c,f[0],data+2,1,0,LIO_READ);
    CHECK(!aio_read(&a) && !aio_read(&b) && !aio_read(&c));
    const struct aiocb *set[]={NULL,&a,&b};
    struct timespec delay={0,2000000};
    CHECK(aio_suspend(set,3,&delay)<0 && errno==EAGAIN && aio_error(&a)==EINPROGRESS);
    delay.tv_nsec=1000000000;
    CHECK(aio_suspend(set,3,&delay)<0 && errno==EINVAL);
    CHECK(aio_cancel(f[0],&a)==AIO_NOTCANCELED);
    CHECK(aio_cancel(f[0],&b)==AIO_CANCELED);
    CHECK(aio_error(&b)==ECANCELED && aio_return(&b)==-1 && errno==ECANCELED);
    CHECK(!aio_suspend(set,3,NULL) && aio_cancel(f[0],&b)==AIO_ALLDONE);
    pthread_t id;
    void *ret;
    CHECK(!pthread_create(&id,NULL,suspend_reader,&a));
    CHECK(!pthread_cancel(id) && !pthread_join(id,&ret) && ret==PTHREAD_CANCELED);
    CHECK(aio_cancel(f[0],NULL)==AIO_NOTCANCELED && aio_error(&c)==ECANCELED);
    CHECK(aio_return(&c)<0 && errno==ECANCELED);
    /* A blocked descriptor must not stall a file, or a new queue in a fork child. */
    char ch;
    struct aiocb disk;
    init(&disk,file,&ch,1,0,LIO_READ);
    CHECK(!aio_read(&disk) && finish(&disk)==1 && ch=='a');
    pid_t child=fork();
    CHECK(child>=0);
    if (!child) {
        /* Only the parent reads the inherited pipe. Reuse its fd number in the child. */
        CHECK(dup2(file,f[0])==f[0]);
        init(&disk,f[0],&ch,1,1,LIO_READ);
        CHECK(!aio_read(&disk) && finish(&disk)==1 && ch=='b');
        _Exit(0);
    }
    int status;
    CHECK(waitpid(child,&status,0)==child && !status);
    CHECK(write(f[1],"X",1)==1);
    CHECK(finish(&a)==1 && data[0]=='X' && !data[1] && !data[2]);
    CHECK(aio_cancel(f[0],NULL)==AIO_ALLDONE && !close(f[0]) && !close(f[1]));
}
static void capacity(void) {
    int f[2];
    CHECK(!pipe(f));
    struct aiocb jobs[AIO_MAX+1];
    char data[AIO_MAX+1];
    for (int i=0;i<=AIO_MAX;i++) {
        init(jobs+i,f[0],data+i,1,0,LIO_READ);
        if (i==AIO_MAX) CHECK(aio_read(jobs+i)<0 && errno==EAGAIN);
        else CHECK(!aio_read(jobs+i));
    }
    CHECK(aio_cancel(f[0],NULL)==AIO_NOTCANCELED);
    for (int i=1;i<AIO_MAX;i++) CHECK(aio_error(jobs+i)==ECANCELED && aio_return(jobs+i)<0);
    CHECK(!close(f[1]) && finish(jobs)==0 && !close(f[0]));
}
#endif

int main(void) {
    CHECK(!sem_init(&seen,0,0));
    int file=open("aio",O_CREAT|O_RDWR|O_EXCL,0600);
    CHECK(file>=0 && !unlink("aio") && lseek(file,79,SEEK_SET)==79);
    char data[]="abcdef",buf[12]={0};
    struct aiocb a,b,c,skip;
    init(&a,file,data,3,0,LIO_WRITE);
    init(&b,file,data+3,3,3,LIO_WRITE);
    init(&skip,-1,NULL,0,0,LIO_NOP);
    struct aiocb *jobs[]={&a,NULL,&skip,&b};
    CHECK(!lio_listio(LIO_WAIT,jobs,4,NULL));
    CHECK(!aio_error(&a) && !aio_error(&b) && aio_return(&a)==3 && aio_return(&b)==3);
    CHECK(lseek(file,0,SEEK_CUR)==79);
    init(&c,file,NULL,0,0,LIO_NOP);
    CHECK(!aio_fsync(O_SYNC,&c) && finish(&c)==0);
    init(&a,file,buf,sizeof buf,1,LIO_READ);
    a.aio_sigevent.sigev_notify=SIGEV_THREAD;
    a.aio_sigevent.sigev_notify_function=note;
    a.aio_sigevent.sigev_value.sival_int=37;
    CHECK(!aio_read(&a));
    notified(37);
    CHECK(finish(&a)==5 && !memcmp(buf,"bcdef",5));
    init(&a,file,buf,3,0,LIO_READ);
    init(&b,file,buf+3,3,3,LIO_READ);
    struct sigevent event={0};
    event.sigev_notify=SIGEV_THREAD;
    event.sigev_notify_function=note;
    event.sigev_value.sival_int=83;
    CHECK(!lio_listio(LIO_NOWAIT,jobs,4,&event));
    notified(83);
    CHECK(!aio_error(&a) && !aio_error(&b) && aio_return(&a)==3 && aio_return(&b)==3);
    CHECK(!memcmp(buf,data,6));
    init(&a,file,data,6,6,LIO_WRITE);
    CHECK(!aio_write(&a) && finish(&a)==6);
    init(&a,file,buf,1,12,LIO_READ);
    CHECK(!aio_read(&a) && finish(&a)==0 && lseek(file,0,SEEK_CUR)==79);
#ifdef NPK
    CHECK(sysconf(_SC_AIO_MAX)==AIO_MAX && sysconf(_SC_AIO_LISTIO_MAX)==AIO_LISTIO_MAX);
    CHECK(sysconf(_SC_AIO_PRIO_DELTA_MAX)==0 && sysconf(_SC_ASYNCHRONOUS_IO)>0);
    CHECK(aio_fsync(0,&a)<0 && errno==EINVAL);
    CHECK(lio_listio(-1,jobs,4,NULL)<0 && errno==EINVAL);
    CHECK(lio_listio(LIO_WAIT,jobs,AIO_LISTIO_MAX+1,NULL)<0 && errno==EINVAL);
    CHECK(aio_cancel(-1,NULL)==-1 && errno==EBADF);
    a.aio_reqprio=1;
    CHECK(aio_read(&a)<0 && errno==EINVAL);
    init(&a,-1,buf,1,0,LIO_READ);
    init(&b,file,buf+3,3,3,LIO_READ);
    CHECK(lio_listio(LIO_WAIT,jobs,4,NULL)<0 && errno==EIO);
    CHECK(aio_error(&a)==EBADF && aio_return(&a)==-1 && errno==EBADF);
    CHECK(!aio_error(&b) && aio_return(&b)==3);
    struct sigaction sa={0};
    sa.sa_flags=SA_SIGINFO;
    sa.sa_sigaction=handler;
    CHECK(!sigaction(SIGUSR1,&sa,NULL));
    init(&a,file,buf,1,0,LIO_READ);
    a.aio_sigevent.sigev_notify=SIGEV_SIGNAL;
    a.aio_sigevent.sigev_signo=SIGUSR1;
    a.aio_sigevent.sigev_value.sival_int=48;
    CHECK(!aio_read(&a));
    while (sem_wait(&seen)<0) CHECK(errno==EINTR);
    CHECK(delivered==48 && finish(&a)==1);
    blocked(file);
    capacity();
    for (int i=0;i<128;i++) {
        init(&a,file,data,6,0,LIO_WRITE);
        init(&b,file,buf,6,0,LIO_READ);
        init(&c,file,NULL,0,0,LIO_NOP);
        CHECK(!aio_write(&a) && !aio_read(&b) && !aio_fsync(O_DSYNC,&c));
        CHECK(finish(&c)==0 && !aio_error(&a) && !aio_error(&b));
        CHECK(aio_return(&a)==6 && aio_return(&b)==6 && !memcmp(data,buf,6));
    }
#endif
    CHECK(!close(file) && !sem_destroy(&seen));
    printf("aio %.6s offset 79 notify %d\n",buf,value);
    return 0;
}
