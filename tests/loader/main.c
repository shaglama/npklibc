#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern int bridge(void);
extern int *shared_slot(void);
extern void change_const(void);
static _Thread_local int mine=23;
static int before;
static void mark(char c) { if (write(1,&c,1)!=1) _Exit(90); }
__attribute__((constructor)) static void init(void)
{
    if (mine!=23 || *shared_slot()!=19) _Exit(91);
    before=bridge();
    mark('I');
}
__attribute__((destructor)) static void fini(void) { mark('F'); }

static void *worker(void *old)
{
    struct in_addr a={0};
    int *p=shared_slot();
    if (p==old || mine!=23 || *p!=19 || errno || strcmp(inet_ntoa(a),"0.0.0.0")) return NULL;
    mine++;
    *p=1;
    errno=EIO;
    return old;
}

int main(int argc, char **argv)
{
    if (argc!=2 || !getenv("TOKEN") || strcmp(getenv("TOKEN"),"ok")) return 10;
    if (*argv[1]=='p') change_const();
    int *p=shared_slot();
    if (before<0 || *p!=19 || mine!=23) return 11;
    *p=41;
    mine=24;
    struct in_addr a={0xffffffffU};
    char *held=inet_ntoa(a);
    if (strcmp(held,"255.255.255.255")) return 15;
    pthread_t t;
    void *answer;
    errno=EDOM;
    if (pthread_create(&t,NULL,worker,p) || pthread_join(t,&answer)) return 12;
    if (errno!=EDOM || answer!=p || *p!=41 || mine!=24) return 13;
#ifdef NPK
    if (strcmp(held,"255.255.255.255")) return 14;
#endif
    printf(":%d:%d:%d\n",before,*p,mine);
    fflush(stdout);
    return 0;
}
