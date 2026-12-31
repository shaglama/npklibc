/* Inspect the ABI under our own crt1 only. Each fault runs in a child
   process, separate from both the runner and the successful checks. */
#define _GNU_SOURCE
#include <errno.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <unistd.h>

extern void *__npk_tls_create(void *);
extern int __npk_tls_release(void *);
extern int __cxa_thread_atexit_impl(void (*)(void *), void *, void *);

#if defined(BSS_ONLY)
_Alignas(64) static _Thread_local volatile unsigned char data[2051];
#elif defined(DATA_ONLY)
static _Thread_local volatile unsigned char data[3]={19,18,17};
#endif

static void unexpected(void *arg) { (void)arg; _Exit(17); }

int main(int argc, char **argv, char **env)
{
    unsigned long *self;
    __asm__ volatile ("movq %%fs:0,%0" : "=r"(self));
    if (!self || self[0]!=(unsigned long)self || (void *)(self+1)!=&errno || !self[14]) return 1;
    if (self[18] || self[19]) return 15; /* no owned robust locks or pending initializers */
    if (self[20] || self[21] || self[23]!=~0UL || self[53]) return 16;
    while (*env) ++env;
    unsigned long *aux=(unsigned long *)(env+1);
    while (aux[0] && aux[0]!=25) aux+=2;
    if (!aux[0]) return 2;
    const unsigned char *seed=(const unsigned char *)aux[1];
    const unsigned char *guard=(const unsigned char *)(self+5);
    if (guard[0]) return 3;
    for (int i=1;i<8;i++) if (guard[i]!=seed[i]) return 4;
#ifdef BSS_ONLY
    if ((unsigned long)data%64 || (unsigned long)self-(unsigned long)data!=2112) return 5;
    for (int i=0;i<2051;i++) if (data[i]) return 6;
    data[2050]=1;
#elif defined(DATA_ONLY)
    if ((unsigned long)self-(unsigned long)data!=3 || data[0]!=19 || data[1]!=18 || data[2]!=17) return 7;
#else
    if (self[3] || self[4]) return 8;
#endif
    if (!__npk_tls_release(NULL) || !__npk_tls_release(self)) return 9;
    if (argc>1) {
        if (*argv[1]=='c') {
            /* The compiler's own epilogue must detect this. */
            __asm__ volatile ("xorq $256,%%fs:40" ::: "memory");
            return 10;
        }
        if (*argv[1]=='m') {
            struct rlimit limit={1,1};
            if (setrlimit(RLIMIT_AS,&limit)) return 11;
            errno=EDOM;
            if (__npk_tls_create(NULL) || !__cxa_thread_atexit_impl(unexpected,NULL,NULL) ||
                errno!=EDOM) return 12;
            return 0;
        }
    }
    for (int i=0;i<4096;i++) {
        unsigned long *tp=__npk_tls_create(self);
        if (!tp || tp[0]!=(unsigned long)tp || tp[1] || tp[2] || !tp[3] || !tp[4] ||
            tp[5]!=self[5] || tp[6] || tp[14]!=(unsigned long)self || tp[18] || tp[19]) return 13;
        if (argc>1 && *argv[1]=='g') *(volatile char *)tp[3]=1;
        if (__npk_tls_release(tp)) return 14;
    }
    return 0;
}
