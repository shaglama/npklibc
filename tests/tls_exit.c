#include <stdlib.h>
#include <unistd.h>

/* Cross two registration page boundaries, including registration during
   teardown. The static glibc reference accepts its own DSO token. */
extern int __cxa_thread_atexit_impl(void (*)(void *), void *, void *);
#ifdef NPK
#define TOKEN NULL
#else
extern void *__dso_handle;
#define TOKEN (&__dso_handle)
#endif
enum { COUNT=513 };
static _Thread_local int next=COUNT;
static int order[COUNT];

static void added(void *arg)
{
    if (arg!=&next || next!=COUNT-1) _Exit(11);
    write(1,"+",1);
}

static void pop(void *arg)
{
    if (next<=0 || arg!=&order[--next]) _Exit(12);
    if (next==COUNT-1) {
        write(1,"T",1);
        if (__cxa_thread_atexit_impl(added,&next,TOKEN)) _Exit(13);
    }
    if (next==0) write(1,"D",1);
}

static void normal(void)
{
    if (next) _Exit(14);
    write(1,"A",1);
}

static void fast(void) { write(1,"Q",1); }

int main(int argc, char **argv)
{
    for (int i=0;i<COUNT;i++)
        if (__cxa_thread_atexit_impl(pop,&order[i],TOKEN)) return 1;
    if (atexit(normal) || at_quick_exit(fast)) return 2;
    if (argc>1) {
        if (*argv[1]=='e') exit(3);
        if (*argv[1]=='q') quick_exit(4);
        if (*argv[1]=='i') _Exit(5);
    }
    return 0;
}
