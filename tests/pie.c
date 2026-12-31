/* Exercise the same entry path across several links of this translation unit. */
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(c) do { if (!(c)) _Exit(__LINE__); } while (0)
extern const unsigned char __ehdr_start[];
static int value=37;
static int *volatile pointer=&value;
static int *volatile protected_ptr __attribute__((section(".data.rel.ro")))=&value;
static _Thread_local int *volatile initial=&value;
static _Thread_local int zero;
static unsigned int step;
static void mark(char c) { CHECK(write(1,&c,1)==1); }
static void (*volatile callback)(char)=mark;
static const char *volatile tail=&"abcdef"[3];

/* Place a pointer at a non-word boundary and force more than one RELR bitmap. */
struct __attribute__((packed)) record { char pad; int *ptr; };
static volatile struct record packed={0,&value};
#define EIGHT &value,&value,&value,&value,&value,&value,&value,&value
#define BLOCK EIGHT,EIGHT,EIGHT,EIGHT,EIGHT,EIGHT,EIGHT,EIGHT
static int *volatile vector[]={BLOCK,BLOCK,EIGHT};

#ifdef WIDE_TLS
extern int fresh_image(void);
#endif

#ifdef NPK
static void pre(int argc,char **argv,char **envp)
{
    CHECK(argc==2 && !strcmp(argv[1],"test") && envp && *envp);
    CHECK(!step && initial==&value && !zero && *pointer==37);
#ifdef WIDE_TLS
    CHECK(fresh_image());
#endif
    step=1;
    callback('P');
}
static void (*const early)(int,char **,char **) __attribute__((used,section(".preinit_array")))=pre;
#endif

static void late(void) { mark('A'); }
static void from_init(void) { mark('C'); }
static void quick(void) { mark('Q'); }

__attribute__((constructor(201))) static void second(void)
{
    CHECK(step==2 && zero==17);
    step=3;
    callback('2');
}
__attribute__((constructor(101))) static void first(void)
{
#ifdef NPK
    CHECK(step==1);
#else
    CHECK(step==0);
#endif
    CHECK(initial==&value && *initial==37 && zero==0);
    CHECK(pointer==&value && protected_ptr==&value && packed.ptr==&value);
    CHECK(!strcmp(tail,"def") && callback==mark);
    for (int i=0;i<136;i++) CHECK(vector[i]==&value);
    CHECK(!atexit(from_init));
    step=2;
    zero=17;
    callback('1');
}
__attribute__((destructor(101))) static void last(void) { mark('a'); }
__attribute__((destructor(201))) static void earlier(void)
{
    mark('b');
#ifdef NPK
    if (*getenv("MODE")=='n') exit(44);
#endif
}

static void *worker(void *arg)
{
    CHECK(arg!=&initial && initial==&value && *initial==37 && zero==0);
#ifdef WIDE_TLS
    CHECK(fresh_image());
#endif
    zero=19;
    initial=NULL;
    return &value;
}

int main(int argc,char **argv)
{
    CHECK(argc==2 && !strcmp(argv[1],"test") && step==3);
    CHECK(!memcmp(__ehdr_start,"\177ELF",4));
    uintptr_t base=(uintptr_t)__ehdr_start;
    CHECK(write(1,&base,sizeof base)==sizeof base);
    CHECK(initial==&value && zero==17);
    pthread_t t;
    void *out;
    CHECK(!pthread_create(&t,NULL,worker,(void *)&initial));
    CHECK(!pthread_join(t,&out) && out==&value && zero==17 && initial==&value);
    CHECK(!atexit(late) && !at_quick_exit(quick));
    callback('M');
    const char *mode=getenv("MODE");
    CHECK(mode);
    if (*mode=='q') quick_exit(40);
    if (*mode=='i') _Exit(41);
    if (*mode=='e') exit(42);
    if (*mode=='p') protected_ptr=NULL;
    return 43;
}
