/* The full TLS image must fit independently of the minimum-size stack.
   The large mapping also exercises the non-cached release path. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdint.h>
#include <errno.h>
#include <stdlib.h>
_Alignas(8192) static _Thread_local volatile unsigned char init[65538]={6,[65537]=9};
static _Thread_local volatile unsigned char zero[17000];
static pthread_key_t k;
static int token,seen;
static void destructor(void *v) {
    if (v!=&token || pthread_getspecific(k) || init[0]!=99) _Exit(24);
    seen++;
}
static void *child(void *arg) {
    pthread_attr_t a;
    size_t n;
    if (pthread_getattr_np(pthread_self(),&a) || pthread_attr_getstacksize(&a,&n) ||
        n!=(size_t)PTHREAD_STACK_MIN || pthread_attr_destroy(&a)) _Exit(20);
    if ((uintptr_t)init%8192 || init[0]!=6 || init[65537]!=9 || zero[16999] || errno) _Exit(21);
    if (pthread_setspecific(k,arg)) _Exit(22);
    init[0]=99;
    zero[16999]=11;
    pthread_exit(arg);
}
int main(void) {
    pthread_attr_t a;
    if (pthread_attr_init(&a) || pthread_attr_setstacksize(&a,PTHREAD_STACK_MIN) ||
        pthread_attr_setguardsize(&a,0) || pthread_key_create(&k,destructor)) return 1;
    for(int i=0;i<50;i++) {
        void *ret=NULL;
        pthread_t th;
        if(pthread_create(&th,&a,child,&token) || pthread_join(th,&ret) ||
            ret!=&token || seen!=i+1 || init[0]!=6 || zero[16999]) return 2;
    }
    return pthread_key_delete(k) || pthread_attr_destroy(&a);
}
