/* Small libraries and a scripted driver for tests/loader_edges.py. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

__attribute__((unused)) static void text(const char *s)
{
    size_t n=strlen(s);
    if (write(1,s,n)!=(ssize_t)n) _exit(90);
}
__attribute__((unused)) static void mark(int c) { text((char[]){(char)c,0}); }

#ifdef DRIVER
/* Each argument is one step. The first character selects it. */
int main(int argc,char **argv)
{
    void *h=NULL,*p;
    for (int i=1;i<argc;i++) {
        const char *s=argv[i]+1;
        int (*f)(void);
        char out[16];
        switch (argv[i][0]) {
        case '+': /* open */
        case '*': /* open for global use */
            p=dlopen(s,RTLD_NOW|(argv[i][0]=='*' ? RTLD_GLOBAL : 0));
            mark(p ? '+' : '!');
            if (p) h=p;
            break;
        case '-': /* close the latest handle */
            mark(dlclose(h) ? '!' : '-');
            break;
        case '?': /* still loaded */
            p=dlopen(s,RTLD_NOW|RTLD_NOLOAD);
            mark(p ? 'y' : 'n');
            if (p) dlclose(p);
            break;
        case '=': /* call through the latest handle */
        case '@': /* call through the global scope */
            f=(int (*)(void))dlsym(argv[i][0]=='=' ? h : RTLD_DEFAULT,s);
            if (f) { snprintf(out,sizeof out,"%d",f()); text(out); }
            else mark('!');
            break;
        case '/':
            if (chdir(s)) return 91;
            break;
        case '.': /* explain the last failure */
            s=dlerror();
            text(s ? s : "no error");
            break;
        default:
            return 92;
        }
    }
    return 0;
}
#else
#ifdef EVENT
__attribute__((constructor)) static void up(void) { mark(EVENT); }
__attribute__((destructor)) static void down(void) { mark(EVENT+32); }
#endif
#ifdef VALUE
int value(void) { return VALUE; }
#endif
#ifdef NEXT
int next(void)
{
    int (*f)(void)=(int (*)(void))dlsym(RTLD_NEXT,"value");
    return f ? f() : -1;
}
#endif
#ifdef SHARED /* a constructor with a global name */
__attribute__((constructor)) void init(void) { mark(SHARED); }
#endif
#ifdef HOLD /* Own a handle from the constructor to the destructor. */
extern int value(void);
static void *held;
__attribute__((constructor)) static void take(void)
{
    held=dlopen(HOLD,RTLD_NOW);
    mark(held ? 'T' : '!');
}
__attribute__((destructor)) static void drop(void)
{
    mark(held && !dlclose(held) ? 't' : '!');
    mark('0'+value());
}
#endif
#ifdef CARRY /* The SysV hash of this name needs 33 bits before masking. */
extern int ZZZZZW9p(void);
int carry(void) { return ZZZZZW9p(); }
#endif
#ifdef LATER
int later(void) { return dlopen("beside.so",RTLD_NOW) ? 1 : 0; }
#endif
#endif
