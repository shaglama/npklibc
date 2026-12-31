#define _GNU_SOURCE
#include <sys/uio.h>
#include <sys/socket.h>
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#define CHECK(e) do { if (!(e)) _Exit(__LINE__); } while (0)

static int pair[2],mode,pending,cleaned;
static sem_t ready;
static void cleanup(void *data)
{
    (void)data;
    cleaned++;
}

static void *worker(void *v)
{
    char ch='!';
    struct iovec iov={&ch,1};
    struct mmsghdr msg={0};
    msg.msg_hdr.msg_iov=&iov;
    msg.msg_hdr.msg_iovlen=1;
    int fd=pair[0];
    pthread_cleanup_push(cleanup,NULL);
    if (pending) {
        CHECK(!pthread_cancel(pthread_self()));
        fd=-1;
    }
    CHECK(!sem_post(&ready));
    switch (mode) {
    case 0: readv(fd,&iov,1); break;
    case 1: writev(fd,&iov,1); break;
    case 2: recvmsg(fd,&msg.msg_hdr,0); break;
    case 3: sendmsg(fd,&msg.msg_hdr,0); break;
    case 4: recvmmsg(fd,&msg,1,0,NULL); break;
    case 5: sendmmsg(fd,&msg,1,0); break;
    case 6: preadv2(fd,&iov,1,-1,0); break;
    case 7: pwritev2(fd,&iov,1,-1,0); break;
    case 8: pread(fd,&ch,1,0); break;
    case 9: pwrite(fd,&ch,1,0); break;
    case 10: preadv(fd,&iov,1,0); break;
    case 11: pwritev(fd,&iov,1,0); break;
    }
    pthread_cleanup_pop(0);
    return v;
}

static void exercise(int n)
{
    for (mode=0;mode<n;mode++) {
        pthread_t t;
        void *out;
        cleaned=0;
        CHECK(!pthread_create(&t,NULL,worker,NULL));
        CHECK(!sem_wait(&ready));
        if (!pending) {
            struct timespec delay={0,3000000};
            CHECK(!nanosleep(&delay,NULL) && !pthread_cancel(t));
        }
        CHECK(!pthread_join(t,&out));
        CHECK(out==PTHREAD_CANCELED && cleaned==1);
    }
}

int main(void)
{
    CHECK(!socketpair(AF_UNIX,SOCK_STREAM,0,pair) && !sem_init(&ready,0,0));
    char fill[4096]={0};
    while (send(pair[0],fill,sizeof fill,MSG_DONTWAIT)>0) { }
    CHECK(errno==EAGAIN);
#ifdef NPK
    pending=1;
    exercise(12);
    pending=0;
    exercise(8);
#else
    exercise(4);
#endif
    CHECK(!close(pair[0]) && !close(pair[1]) && !sem_destroy(&ready));
    return 0;
}
