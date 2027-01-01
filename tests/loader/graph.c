/* A -> B -> A is a real DT_NEEDED cycle. Both edges also reach the
   same counter via two names for one inode. */
#if defined(COUNTER) || defined(LEFT) || defined(RIGHT)
#include <unistd.h>
#if defined(COUNTER)
#define MARK "Kk"
#elif defined(LEFT)
#define MARK "Ll"
#else
#define MARK "Rr"
#endif
__attribute__((constructor)) static void start(void) { (void)write(1,MARK,1); }
__attribute__((destructor)) static void stop(void) { (void)write(1,&MARK[1],1); }
#endif
#if defined(IMPORT)
extern int tick(void);
__attribute__((visibility("hidden"))) int (*volatile callback)(void)=tick;
#elif defined(MISSING)
_Thread_local int visible __attribute__((tls_model("initial-exec")));
int leaf(void) { return 0; }
int *slot(void) { return 0; }
#elif defined(COUNTER)
static int n;
int tick(void) { return ++n; }
#elif defined(LEFT)
extern int right(void);
extern int tick(void);
int marker(void) { return 10; }
int left(void) { int first=tick(); return 100*first+right(); }
#elif defined(RIGHT)
extern int marker(void);
extern int tick(void);
int right(void) { return marker()+tick(); }
#else
#include <stdio.h>
#include <string.h>
extern int left(void);

int main(void)
{
    if (left()!=112) return 1;
    /* Global lookup can route both calls to the same tick even if a
       second copy was mapped. Check the backing files independently. */
    FILE *maps=fopen("/proc/self/maps","r");
    if (!maps) return 2;
    char line[8192];
    int seen=0;
    while (fgets(line,sizeof line,maps)) {
        if (strstr(line,"/alias.so\n")) return 3;
        if (strstr(line,"/counter.so\n")) seen=1;
    }
    if (ferror(maps) || fclose(maps)) return 4;
    return !seen;
}
#endif
