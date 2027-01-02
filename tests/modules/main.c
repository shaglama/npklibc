#define _GNU_SOURCE
#include <dlfcn.h>
#if !defined(NPK) && !defined(MUSL)
#include <link.h>
#endif
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

static char events[256];
static int n;
void event(int ch)
{
    if (n==255 || write(1,&(char){(char)ch},1)!=1) _Exit(98);
    events[n++]=(char)ch;
}
int supply(void) { return 12; }
typedef int (*call)(void);
typedef int *(*slot)(void);
static void *plugin;
static int *initial;
static pthread_barrier_t gate;
static void *worker(void *arg)
{
    const char *missing=arg;
    int *p=dlsym(plugin,"counter");
    slot instance=(slot)dlsym(plugin,"instance");
    if (!p || p==initial || *p!=7 || !instance || instance()!=p) _Exit(50);
    *p=missing[0];
    if (dlsym(plugin,missing)) _Exit(51);
    pthread_barrier_wait(&gate);
    const char *e=dlerror();
    if (!e || !strstr(e,missing) || dlerror() || *p!=missing[0]) _Exit(52);
    return arg;
}
static int problem(const char *key)
{
    const char *s=dlerror();
    return s && strstr(s,key) && !dlerror();
}
#ifdef NPK
/* The worker closes the only handle before its destructor runs. */
static void *register_and_close(void *name)
{
    call retain=(call)dlsym(plugin,name);
    if (!retain || retain() || dlclose(plugin) || strcmp(events,"LP")) _Exit(37);
    return NULL;
}

/* Keep one worker alive across more generations than the slot count. */
static void *persistent(void *unused)
{
    for (int i=0;i<70;i++) {
        pthread_barrier_wait(&gate);
        void *h=dlopen("plugin.so",RTLD_NOW);
        if (!h || h!=plugin) _Exit(53);
        slot instance=(slot)dlsym(h,"instance");
        int *p=instance ? instance() : NULL;
        if (!p || *p!=7) _Exit(54);
        *p=88;
        if (dlclose(h)) _Exit(55);
        pthread_barrier_wait(&gate);
    }
    return unused;
}
static int repeat(void)
{
    pthread_t thread;
    if (pthread_barrier_init(&gate,NULL,2) || pthread_create(&thread,NULL,persistent,NULL)) return 56;
    for (int i=0;i<70;i++) {
        n=0;
        events[0]=0;
        if (dlopen("broken.so",RTLD_NOW) || !problem("not_provided")) return 57;
        if (dlopen("invalid.so",RTLD_NOW) || !problem("invalid.so")) return 58;
        plugin=dlopen("plugin.so",RTLD_NOW);
        if (!plugin) return 59;
        pthread_barrier_wait(&gate);
        for (int j=0;j<8;j++) {
            void *copy=dlopen("plugin.so",RTLD_NOW);
            if (copy!=plugin || !dlsym(copy,"answer") || dlclose(copy)) return 60;
        }
        pthread_barrier_wait(&gate);
        if (dlclose(plugin) || memcmp(events,"LPpl",4)) return 61;
    }
    return pthread_join(thread,NULL) || pthread_barrier_destroy(&gate);
}
#endif

int main(int argc,char **argv)
{
    if (argc!=2 || dlerror()) return 1;
#ifdef NPK
    if (!strcmp(argv[1],"repeat")) return repeat();
    if (!strcmp(argv[1],"TPOFF64.so") || !strcmp(argv[1],"TLSDESC.so")) {
        if (dlopen(argv[1],RTLD_NOW) || !problem(argv[1]) || n) return 35;
        void *good=dlopen("plugin.so",RTLD_NOW);
        if (!good || dlclose(good) || strcmp(events,"LPpl")) return 36;
        return 0;
    }
    if (dlsym(RTLD_NEXT,"dlopen")!=(void *)dlopen) return 31;
#endif
    void *main_image=dlopen(NULL,RTLD_NOW);
    if (!main_image || dlsym(main_image,"supply")!=(void *)supply || dlclose(main_image)) return 2;
    if (dlopen("missing-704.so",RTLD_NOW) || !problem("missing-704.so")) return 3;
    if (dlopen("broken.so",RTLD_NOW) || !problem("not_provided") || n) return 4;
    plugin=dlopen("plugin.so",RTLD_LAZY|RTLD_LOCAL);
    if (!plugin) { fprintf(stderr,"%s\n",dlerror()); return 5; }
    if (strcmp(events,"LP")) return 6;
    if (!strcmp(argv[1],"exit")) return 0;
#ifdef NPK
    if (!strcmp(argv[1],"retain_key") || !strcmp(argv[1],"retain_tls")) {
        pthread_t thread;
        if (pthread_create(&thread,NULL,register_and_close,argv[1]) || pthread_join(thread,NULL)) return 38;
        return strcmp(events,"LPT")!=0;
    }
    if (!strcmp(argv[1],"retain") || !strcmp(argv[1],"retain_quick") || !strcmp(argv[1],"retain_fork")) {
        call retain=(call)dlsym(plugin,argv[1]);
        /* On early unload, leave without dispatching an unmapped callback. */
        if (!retain || retain() || dlclose(plugin) || strcmp(events,"LP")) _Exit(32);
        if (!strcmp(argv[1],"retain_quick")) quick_exit(0);
        if (!strcmp(argv[1],"retain_fork")) {
            pid_t child=fork();
            if (child<0) return 39;
            if (!child) {
                void *h=dlopen("plugin.so",RTLD_NOW|RTLD_NOLOAD);
                _Exit(!h || dlclose(h) || strcmp(events,"LPX"));
            }
            int status;
            if (waitpid(child,&status,0)!=child || !WIFEXITED(status) || WEXITSTATUS(status)) return 40;
        }
        return 0;
    }
    if (!strcmp(argv[1],"keep")) {
        void *h=dlopen("plugin.so",RTLD_NOW|RTLD_NODELETE);
        call tick=(call)dlsym(h,"tick");
        if (h!=plugin || !tick || tick()!=1 || dlclose(h) || dlclose(plugin)) return 33;
        h=dlopen("plugin.so",RTLD_NOW|RTLD_NOLOAD);
        if (h!=plugin || tick()!=2 || dlclose(h) || strcmp(events,"LP")) return 34;
        return 0;
    }
#endif
    void *other=dlopen("alias.so",RTLD_NOW);
    if (other!=plugin || strcmp(events,"LP")) return 7;
    call answer=(call)dlsym(plugin,"answer"),leaf=(call)dlsym(plugin,"leaf");
    if (!answer || answer()!=42 || !leaf || leaf()!=30) return 8;
    {
        Dl_info di={0}, main_di={0};
        if (!dladdr((void *)answer,&di) || !di.dli_fname || !strstr(di.dli_fname,"plugin.so") ||
            !di.dli_fbase || !di.dli_sname || strcmp(di.dli_sname,"answer") || di.dli_saddr!=(void *)answer) return 70;
        if (!dladdr((void *)supply,&main_di) || !main_di.dli_fname || !main_di.dli_fbase ||
            !main_di.dli_sname || strcmp(main_di.dli_sname,"supply") || main_di.dli_saddr!=(void *)supply) return 71;
        if (dladdr((void *)0x1,&main_di)!=0) return 72;
#ifndef MUSL
        long lmid=-1;
        if (dlinfo(plugin,RTLD_DI_LMID,&lmid)!=0 || lmid!=0) return 73;
        char origin[512]={0};
        if (dlinfo(plugin,RTLD_DI_ORIGIN,origin)!=0 || !origin[0]) return 74;
        struct link_map *lm=NULL;
        if (dlinfo(plugin,RTLD_DI_LINKMAP,&lm)!=0 || !lm || !lm->l_name ||
            !strstr(lm->l_name,"plugin.so") || (void *)lm->l_addr!=di.dli_fbase) return 75;
        if (dlinfo(plugin,999,&lmid)!=-1 || !dlerror() || dlerror()) return 76;
#endif
    }
    if (dlsym(RTLD_DEFAULT,"answer") || !problem("answer")) return 9;
    if (dlclose(other) || answer()!=42 || strcmp(events,"LP")) return 10;
    slot instance=(slot)dlsym(plugin,"instance");
    initial=dlsym(plugin,"counter");
    if (!instance || !initial || *initial!=7 || instance()!=initial) return 11;
    *initial=99;
    if (pthread_barrier_init(&gate,NULL,3)) return 12;
    char a[]="alpha_missing",b[]="beta_missing";
    pthread_t first,second;
    if (pthread_create(&first,NULL,worker,a) || pthread_create(&second,NULL,worker,b)) return 13;
    if (dlsym(plugin,"main_missing")) return 14;
    pthread_barrier_wait(&gate);
    if (!problem("main_missing")) return 15;
    void *value;
    if (pthread_join(first,&value) || value!=a || pthread_join(second,&value) || value!=b ||
        *initial!=99 || pthread_barrier_destroy(&gate)) return 16;
#ifdef NPK
    if (dlopen("client.so",RTLD_NOW) || !problem("answer")) return 17;
    other=dlopen("plugin.so",RTLD_NOLOAD|RTLD_NOW|RTLD_GLOBAL);
    if (other!=plugin || dlsym(RTLD_DEFAULT,"answer")!=(void *)answer || dlclose(other)) return 18;
    void *client=dlopen("client.so",RTLD_NOW);
    if (!client || dlclose(plugin)) return 19;
    call use=(call)dlsym(client,"use");
    if (!use || use()!=42 || strcmp(events,"LP")) return 20;
    if (dlclose(client) || strcmp(events,"LPpl")) return 21;
    if (!dlclose(plugin) || !problem("handle")) return 22;
    if (dlopen("plugin.so",RTLD_NOLOAD|RTLD_NOW) || !dlerror()) return 23;
    if (dlopen("plugin.so",RTLD_LAZY|RTLD_NOW) || !problem("mode")) return 24;
#else
    if (dlclose(plugin)) return 25;
#endif
#ifndef MUSL
    if (strcmp(events,"LPpl")) return 26;
    void *newer=dlopen("plugin.so",RTLD_NOW);
    if (!newer || strcmp(events,"LPplLP")) return 27;
    call tick=(call)dlsym(newer,"tick");
    instance=(slot)dlsym(newer,"instance");
    if (!tick || tick()!=1 || !instance || !instance() || *(int *)dlsym(newer,"counter")!=7) return 28;
#ifdef NPK
    if (dlsym(plugin,"answer") || !problem("handle")) return 29;
#endif
    if (dlclose(newer) || strcmp(events,"LPplLPpl")) return 30;
#endif
    return 0;
}
