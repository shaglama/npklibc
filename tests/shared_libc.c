/* Independent allocations, per-thread locale and a shared output stream. */
#define _GNU_SOURCE
#include <errno.h>
#include <locale.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
enum { N=4, ROUNDS=180 };
static FILE *out;
static pthread_barrier_t bar;
static locale_t locales[2];
static char keys[N][12];
static unsigned char *hand[N];

static void meet(void)
{
    int rc=pthread_barrier_wait(&bar);
    CHECK(!rc || rc==PTHREAD_BARRIER_SERIAL_THREAD);
}

static void *writer(void *arg)
{
    int i=*(int *)arg;
    locale_t old=uselocale(locales[i%2]);
    CHECK(old!=0);
    meet();
    CHECK(uselocale(0)==locales[i%2]);
    CHECK((MB_CUR_MAX>1)==(i%2));
    hand[i]=calloc(2049,1);
    CHECK(hand[i] && !hand[i][2048]);
    hand[i][2048]=i+1;
    meet();
    int j=(i+1)%N;
    CHECK(hand[j][2048]==j+1);
    free(hand[j]);
    for (int k=0;k<ROUNDS;k++) {
        size_t n=1+((k*313+i*997)%14000);
        unsigned char *p=malloc(n);
        CHECK(p!=NULL);
        memset(p,i+1,n);
        p=realloc(p,n+2048);
        CHECK(p && p[0]==i+1 && p[n-1]==i+1);
        free(p);
        char *buf=NULL;
        size_t len=0;
        FILE *f=open_memstream(&buf,&len);
        CHECK(f && fprintf(f,"%d-%d",i,k)>0 && !fclose(f));
        CHECK(len>=3 && buf[0]==i+'0' && buf[len]==0);
        free(buf);
        CHECK(uselocale(0)==locales[i%2]);
        struct tm tm;
        time_t when=86400*i;
        CHECK(localtime_r(&when,&tm) && tm.tm_mday==i+1);
#ifdef NPK
        CHECK(!setenv(keys[i],"stable",1));
        CHECK(!strcmp(getenv(keys[i]),"stable"));
        CHECK(!unsetenv(keys[i]));
#else
        CHECK(!strcmp(getenv("TZ"),"UTC0"));
#endif
        flockfile(out);
        CHECK(!ftrylockfile(out));
        CHECK(putc_unlocked('A'+i,out)=='A'+i);
        funlockfile(out);
        CHECK(fprintf(out,"%03d",k)==3);
        CHECK(fputc('\n',out)=='\n');
        funlockfile(out);
    }
    CHECK(uselocale(old)==locales[i%2]);
    return NULL;
}

int main(void)
{
    CHECK(!setenv("TZ","UTC0",1));
    tzset();
    locales[0]=newlocale(LC_ALL_MASK,"C",0);
    locales[1]=newlocale(LC_ALL_MASK,"C.UTF-8",0);
    CHECK(locales[0] && locales[1]);
    out=tmpfile();
    CHECK(out && !pthread_barrier_init(&bar,NULL,N));
    pthread_t workers[N];
    int ids[N];
    for (int i=0;i<N;i++) {
        ids[i]=i;
        CHECK(snprintf(keys[i],sizeof keys[i],"NPK_%d",i)>0);
        CHECK(!pthread_create(workers+i,NULL,writer,ids+i));
    }
    for (int i=0;i<N;i++) CHECK(!pthread_join(workers[i],NULL));
    rewind(out);
    int counts[N]={0};
    char line[8];
    for (int k=0;k<N*ROUNDS;k++) {
        CHECK(fgets(line,sizeof line,out) && strlen(line)==5 && line[4]=='\n');
        int i=line[0]-'A';
        CHECK(i>=0 && i<N && atoi(line+1)==counts[i]++);
    }
    CHECK(fgetc(out)==EOF && feof(out));
    for (int i=0;i<N;i++) CHECK(counts[i]==ROUNDS);
    CHECK(!fclose(out) && !pthread_barrier_destroy(&bar));
    freelocale(locales[1]);
    freelocale(locales[0]);
    return 0;
}
