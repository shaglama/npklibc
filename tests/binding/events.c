#include "events.h"
#include <pthread.h>
#include <errno.h>

extern int *visit(void);
static int *initial;

#ifdef PREINIT
static void pre(void) { mark('P'); }
__attribute__((used,section(".preinit_array"))) static void (*const p)(void)=pre;
#endif
__attribute__((constructor)) static void ready(void) { mark('C'); }
__attribute__((destructor)) static void done(void) { mark('c'); }
static void registered(void) { mark('x'); }
#ifdef NPK
extern int __cxa_thread_atexit_impl(void (*)(void *), void *, void *);
static void final_value(void *p)
{
    if (*(int *)p!=77) _Exit(80);
    mark('T');
}
#endif

static void *late(void *arg)
{
    int *p=visit();
    if (!p || p==initial) return NULL;
    *p=77;
#ifdef NPK
    if (__cxa_thread_atexit_impl(final_value,p,NULL)) return NULL;
#endif
    return arg;
}

int main(int argc, char **argv)
{
    if (argc!=2 || atexit(registered)) return 10;
    mark('M');
    if (argv[1][0]=='q') _Exit(19);
    initial=visit();
    if (!initial) return 11;
    *initial=51;
    for (int i=0;i<3;i++) {
        pthread_t t;
        void *out;
        errno=EDOM;
        if (pthread_create(&t,NULL,late,initial) || pthread_join(t,&out) ||
            out!=initial || *initial!=51 || errno!=EDOM) return 12;
    }
    return 0;
}
