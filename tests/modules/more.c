#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#ifdef STATIC
int main(void)
{
    if (dlopen(NULL,RTLD_NOW)) return 1;
    const char *error=dlerror();
    return !error || !strstr(error,"shared startup") || dlerror()!=NULL;
}
#else
typedef int (*call)(void);
int main(void)
{
    for (int i=0;i<2;i++) {
        void *cycle=dlopen("$ORIGIN/left.so",RTLD_NOW);
        if (!cycle) return 1;
        call left=(call)dlsym(cycle,"left");
        if (!left || left()!=112) return 2;
        void *client=dlopen("customer.so",RTLD_NOW);
        if (!client) return 3;
        call total=(call)dlsym(client,"total");
        call price=(call)dlsym(client,"price");
        if (!total || total()!=3142 || !price || price()!=42) return 4;
        if (dlclose(cycle) || total()!=3142 || dlclose(client)) return 5;
    }
    FILE *maps=fopen("/proc/self/maps","r");
    if (!maps) return 6;
    char line[4096];
    while (fgets(line,sizeof line,maps))
        if (strstr(line,"/left.so") || strstr(line,"/right.so") || strstr(line,"/counter.so") ||
            strstr(line,"/customer.so") || strstr(line,"/cost.so")) return 7;
    return fclose(maps)!=0;
}
#endif
