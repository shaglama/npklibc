#define _GNU_SOURCE
#include <arpa/inet.h>
#include <sys/epoll.h>
#include <sys/select.h>
#include <poll.h>
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)

static int ep,listener,pair[2],mode,cleaned;
static sem_t ready;
static void cleanup(void *p)
{
    (void)p;
    cleaned++;
}
static void *waiter(void *p)
{
    (void)p;
    char b='X';
    struct epoll_event event;
    struct pollfd fd={pair[0],POLLIN,0};
    fd_set set;
    FD_ZERO(&set);
    FD_SET(pair[0],&set);
    sigset_t all;
    CHECK(!sigfillset(&all));
#ifdef NPK
    /* The private cancellation signal must also survive homemade masks. */
    all=~0UL;
#endif
    CHECK(!pthread_sigmask(SIG_SETMASK,&all,NULL));
    pthread_cleanup_push(cleanup,NULL);
    if (mode==14) CHECK(!pthread_cancel(pthread_self()));
    CHECK(!sem_post(&ready));
    switch (mode) {
    case 0: poll(&fd,1,-1); break;
    case 1: ppoll(&fd,1,NULL,&all); break;
    case 2: select(pair[0]+1,&set,NULL,NULL,NULL); break;
    case 3: pselect(pair[0]+1,&set,NULL,NULL,NULL,&all); break;
    case 4: epoll_wait(ep,&event,1,-1); break;
    case 5: epoll_pwait(ep,&event,1,-1,&all); break;
    case 6: recv(pair[0],&b,1,0); break;
    case 7: recvfrom(pair[0],&b,1,0,NULL,NULL); break;
    case 8: accept(listener,NULL,NULL); break;
    case 9: accept4(listener,NULL,NULL,SOCK_CLOEXEC); break;
    case 10: send(pair[0],&b,1,0); break;
    case 11: sendto(pair[0],&b,1,0,NULL,0); break;
#ifdef PWAIT2
    case 12: epoll_pwait2(ep,&event,1,NULL,&all); break;
#endif
#ifdef NPK
    case 13: ppoll(NULL,0,NULL,&all); break;
    case 14: connect(-1,NULL,0); break;
#endif
    }
    pthread_cleanup_pop(0);
    return NULL;
}

int main(void)
{
    CHECK(!sem_init(&ready,0,0) && !socketpair(AF_UNIX,SOCK_STREAM,0,pair));
    ep=epoll_create1(0);
    listener=socket(AF_INET,SOCK_STREAM,0);
    struct sockaddr_in addr={.sin_family=AF_INET};
    addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    CHECK(ep>=0 && listener>=0 && !bind(listener,(struct sockaddr *)&addr,sizeof addr) && !listen(listener,1));
    char data[4096]={0};
    while (send(pair[0],data,sizeof data,MSG_DONTWAIT)>0) { }
    CHECK(errno==EAGAIN);
    int cases=12;
#ifdef PWAIT2
    cases++;
#endif
#ifdef NPK
    cases+=2;
#endif
    for (mode=0;mode<cases;mode++) {
        pthread_t t;
        void *v;
        CHECK(!pthread_create(&t,NULL,waiter,NULL));
        CHECK(!sem_wait(&ready));
        if (mode!=14) {
            struct timespec delay={0,3000000};
            CHECK(!nanosleep(&delay,NULL));
            CHECK(!pthread_cancel(t));
        }
        CHECK(!pthread_join(t,&v) && v==PTHREAD_CANCELED && cleaned==mode+1);
    }
    CHECK(!close(pair[0]) && !close(pair[1]) && !close(listener) && !close(ep) && !sem_destroy(&ready));
    return 0;
}
