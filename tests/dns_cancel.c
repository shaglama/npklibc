#define _GNU_SOURCE
#include <netdb.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <unistd.h>
#include <poll.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#define CHECK(c) do { if (!(c)) _Exit(__LINE__); } while (0)
static int cleaned,family;
static void cleanup(void *unused)
{
    (void)unused;
    cleaned++;
}

static void *lookup(void *arg)
{
    struct addrinfo hints={.ai_family=family},*list=NULL;
    pthread_cleanup_push(cleanup,NULL);
    if (arg) CHECK(!pthread_cancel(pthread_self()));
    if (!getaddrinfo("blocked.test","80",&hints,&list)) freeaddrinfo(list);
    pthread_cleanup_pop(0);
    return NULL;
}

int main(void)
{
    int sock=socket(AF_INET,SOCK_DGRAM,0);
    struct sockaddr_in a={.sin_family=AF_INET,.sin_addr={htonl(INADDR_LOOPBACK)}};
    socklen_t n=sizeof a;
    CHECK(sock>=0 && !bind(sock,(void *)&a,n) && !getsockname(sock,(void *)&a,&n));
    FILE *f=fopen("resolv.conf","w");
    CHECK(f && fprintf(f,"nameserver 127.0.0.1:%u\noptions timeout:8 attempts:1\n",
                       (unsigned)ntohs(a.sin_port))>0 && !fclose(f));
    int slot=dup(sock);
    CHECK(slot>=0 && !close(slot));
    /* Odd rounds wait for an A reply, even ones for A and AAAA together. */
    for (int i=0;i<7;i++) {
        pthread_t t;
        void *result=NULL;
        family=i&1?AF_INET:AF_UNSPEC;
        CHECK(!pthread_create(&t,NULL,lookup,i?NULL:&a));
        if (i) {
            struct pollfd p={.fd=sock,.events=POLLIN};
            char buf[512];
            for (int n=i&1;n<2;n++) CHECK(poll(&p,1,2000)==1 && recv(sock,buf,sizeof buf,0)>12);
            CHECK(!pthread_cancel(t));
        }
        CHECK(!pthread_join(t,&result) && result==PTHREAD_CANCELED && cleaned==i+1);
        CHECK(fcntl(slot,F_GETFD)==-1 && errno==EBADF);
        CHECK(fcntl(slot+1,F_GETFD)==-1 && errno==EBADF);
    }
    CHECK(!close(sock));
    return 0;
}
