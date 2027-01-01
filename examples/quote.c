/* Look up the price function at runtime. Keep the handle until after use. */
#include <dlfcn.h>
#include <stdio.h>

int main(int argc,char **argv)
{
    if (argc!=2) {
        fputs("usage: quote library\n",stderr);
        return 2;
    }
    void *lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if (!lib) {
        fprintf(stderr,"%s\n",dlerror());
        return 1;
    }
    dlerror();
    int (*price)(const char *)=(int (*)(const char *))dlsym(lib,"price");
    const char *error=dlerror();
    if (error || !price) {
        fprintf(stderr,"%s\n",error ? error : "price has no address");
        dlclose(lib);
        return 1;
    }
    int cents=price("notebook");
    printf("notebook $%d.%02d\n",cents/100,cents%100);
    return dlclose(lib)!=0;
}
