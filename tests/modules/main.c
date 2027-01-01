#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>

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
int main(int argc,char **argv)
{
    if (argc!=2 || dlerror()) return 1;
    void *main_image=dlopen(NULL,RTLD_NOW);
    if (!main_image || dlsym(main_image,"supply")!=(void *)supply || dlclose(main_image)) return 2;
    if (dlopen("missing-704.so",RTLD_NOW) || !problem("missing-704.so")) return 3;
    if (dlopen("broken.so",RTLD_NOW) || !problem("not_provided") || n) return 4;
    plugin=dlopen("plugin.so",RTLD_LAZY|RTLD_LOCAL);
    if (!plugin) { fprintf(stderr,"%s\n",dlerror()); return 5; }
    if (strcmp(events,"LP")) return 6;
    if (argv[1][0]=='x') return 0;
    void *other=dlopen("alias.so",RTLD_NOW);
    if (other!=plugin || strcmp(events,"LP")) return 7;
    call answer=(call)dlsym(plugin,"answer"),leaf=(call)dlsym(plugin,"leaf");
    if (!answer || answer()!=42 || !leaf || leaf()!=30) return 8;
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
