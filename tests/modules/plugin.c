#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdlib.h>
#ifdef NPK
#include <pthread.h>
#endif

/* All observable events are recorded by the host. */
extern void event(int ch);
#ifdef LEAF
int leaf(void) { return 30; }
__attribute__((constructor)) static void init(void) { event('L'); }
__attribute__((destructor)) static void fini(void) { event('l'); }
#elif defined(BROKEN)
extern int not_provided(void);
int bad(void) { return not_provided(); }
__attribute__((constructor)) static void init(void) { event('!'); }
#elif defined(CLIENT)
extern int answer(void);
int use(void) { return answer(); }
#else
extern int leaf(void);
extern int supply(void);
_Thread_local int counter=7;
#ifdef NPK
extern int __cxa_thread_atexit_impl(void (*)(void *),void *,void *);
static void deferred(void) { event('X'); }
static void finish(void *p) { event(p==&counter && counter==7 ? 'T' : '!'); }
int retain(void) { return atexit(deferred); }
int retain_quick(void) { return at_quick_exit(deferred); }
int retain_fork(void) { return pthread_atfork(NULL,NULL,deferred); }
int retain_tls(void) { return __cxa_thread_atexit_impl(finish,&counter,NULL); }
int retain_key(void)
{
    pthread_key_t key;
    return pthread_key_create(&key,finish) || pthread_setspecific(key,&counter);
}
#endif
static _Thread_local volatile char pad[8193] __attribute__((aligned(128)));
int *instance(void)
{
    if (((unsigned long)pad&127) || pad[8192]) return NULL;
    pad[8192]=1;
    return &counter;
}
int answer(void) { return leaf()+supply(); }
static int count;
int tick(void) { return ++count; }
__attribute__((constructor)) static void init(void)
{
    void *self=dlopen(NULL,RTLD_NOW);
    if (!self || !dlsym(self,"supply") || dlclose(self)) abort();
    event('P');
}
__attribute__((destructor)) static void fini(void) { event('p'); }
#endif
