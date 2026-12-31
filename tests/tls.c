#define _GNU_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

extern _Thread_local volatile unsigned char image[], zeros[];
extern int fresh_image(void);
static _Thread_local volatile long tag = -37;
#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)

#ifdef NPK
#include <sys/mman.h>
extern void *__npk_tls_create(void *);
extern int __npk_tls_release(void *);
extern long launch(void *, void *, int *, void *);
extern void join_tid(int *);
extern long private_error(void);
extern void npk_chain_reset(int);
extern long last_site(void);
static int exhaust_stack;
#else
#include <pthread.h>
#endif

struct result {
    int id;
    uintptr_t addr, zero_addr, error_addr;
#ifdef NPK
    int tid, destructed;
    void *thread;
    char *stack;
#else
    pthread_t thread;
#endif
};
static int ready[2], proceed[2];
#ifdef NPK
extern int __cxa_thread_atexit_impl(void (*)(void *),void *,void *);
static void finish(void *arg)
{
    struct result *r=arg;
    CHECK(tag==r->id && image[0]==tag && errno==100+r->id);
    r->destructed=1;
}
#endif

void *worker(void *arg)
{
    struct result *r=arg;
    CHECK(fresh_image() && tag==-37 && errno==0);
    r->addr=(uintptr_t)image;
    r->zero_addr=(uintptr_t)zeros;
    r->error_addr=(uintptr_t)&errno;
    image[0]=zeros[8196]=r->id;
    tag=r->id;
#ifdef NPK
    CHECK(private_error()==0 && last_site()==0);
    CHECK(!__cxa_thread_atexit_impl(finish, r, NULL));
#endif
    if (r->id & 1) CHECK(close(-1)==-1 && errno==EBADF);
    else CHECK(access("",F_OK)==-1 && errno==ENOENT);
#ifdef NPK
    npk_chain_reset(600+r->id);
#endif
    errno=100+r->id;
    char c='!';
    CHECK(write(ready[1],&c,1)==1 && read(proceed[0],&c,1)==1);
    CHECK(tag==r->id && image[0]==tag && zeros[8196]==tag && errno==100+tag);
#ifdef NPK
    CHECK(private_error()==((r->id&1) ? EBADF : ENOENT));
    CHECK(last_site()==600+r->id);
#endif
    return NULL;
}

static void pair(int n)
{
    struct result a[2]={{.id=n},{.id=n+1}};
    for (int i=0;i<2;i++) {
        struct result *r=&a[i];
#ifdef NPK
        r->stack=mmap(NULL,131072,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        CHECK(r->stack!=MAP_FAILED && !mprotect(r->stack,4096,PROT_NONE));
        r->thread=__npk_tls_create(r->stack+(exhaust_stack ? 131072 : 8192));
        CHECK(r->thread && launch(r->stack+131072,r->thread,&r->tid,r)>0);
#else
        CHECK(!pthread_create(&r->thread,NULL,worker,r));
#endif
    }
    char c;
    for (int i=0;i<2;i++) CHECK(read(ready[0],&c,1)==1);
    CHECK(image[0]==42 && zeros[8196]==43 && tag==44 && errno==EDOM);
    CHECK(write(proceed[1],"xx",2)==2);
    for (int i=0;i<2;i++) {
        struct result *r=&a[i];
#ifdef NPK
        join_tid(&r->tid);
        CHECK(r->destructed && !__npk_tls_release(r->thread));
        CHECK(!munmap(r->stack,131072));
#else
        CHECK(!pthread_join(r->thread,NULL));
#endif
        CHECK(r->addr!=(uintptr_t)image && r->zero_addr!=(uintptr_t)zeros);
        CHECK(r->error_addr!=(uintptr_t)&errno);
    }
    CHECK(a[0].addr!=a[1].addr && a[0].zero_addr!=a[1].zero_addr);
    CHECK(a[0].error_addr!=a[1].error_addr);
}

int main(int argc, char **argv)
{
#ifdef NPK
    exhaust_stack=argc>1 && *argv[1]=='s';
#else
    (void)argc;
    (void)argv;
#endif
    CHECK(fresh_image() && tag==-37);
    image[0]=42;
    zeros[8196]=43;
    tag=44;
    CHECK(!pipe(ready) && !pipe(proceed));
    errno=EDOM;
    for (int i=1; i<32; i+=2) pair(i);
    CHECK(errno==EDOM);
    CHECK(image[0]==42 && zeros[8196]==43 && tag==44);
    return 0;
}
