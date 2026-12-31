/* Keep a peer alive to exercise multi-thread paths in all libraries.
   Only the calling thread spends CPU time in the measured loops. */
#define _POSIX_C_SOURCE 200809L
#include <locale.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define NPK_BENCH_CLOCK_ID 3L
#include "timer.h"

#define CHECK(e) do { if (!(e)) _exit(__LINE__); } while (0)
enum { CALLS=300000 };
static sem_t parked,release;
static volatile size_t total;
static void *peer(void *arg)
{
    CHECK(!sem_post(&parked) && !sem_wait(&release));
    return arg;
}

int main(void)
{
    FILE *f=tmpfile();
    CHECK(f && setlocale(LC_ALL,"C") && !setenv("NPK_MEASURE","K",1));
    CHECK(!sem_init(&parked,0,0) && !sem_init(&release,0,0));
    pthread_t t;
    CHECK(!pthread_create(&t,NULL,peer,NULL) && !sem_wait(&parked));
    unsigned long row[10]={CALLS,CALLS}, start;
    for (int k=0;k<2;k++) {
        int n=k ? 2049 : 64;
        start=now();
        for (int i=0;i<CALLS;i++) {
            unsigned char *p=malloc(n);
            CHECK(p!=NULL);
            p[n-1]=(unsigned char)i;
            total+=p[n-1];
            free(p);
        }
        row[2+k]=now()-start;
    }
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(getenv("NPK_MEASURE")[0]=='K');
    row[4]=now()-start;
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(MB_CUR_MAX==1);
    row[5]=now()-start;
    start=now();
    for (int i=0;i<CALLS;i++) { flockfile(f); funlockfile(f); }
    row[6]=now()-start;
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(fputc('L',f)=='L');
    row[7]=now()-start;
    flockfile(f);
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(putc_unlocked('U',f)=='U');
    row[8]=now()-start;
    funlockfile(f);
    char buf[64];
    memset(buf,'B',sizeof buf);
    start=now();
    for (int i=0;i<CALLS;i++) CHECK(fwrite(buf,1,sizeof buf,f)==sizeof buf);
    row[9]=now()-start;
    CHECK(!fflush(f) && ftell(f)==66L*CALLS);
    rewind(f);
    CHECK(fgetc(f)=='L');
    CHECK(!fseek(f,CALLS,SEEK_SET) && fgetc(f)=='U');
    CHECK(!fseek(f,-1,SEEK_END) && fgetc(f)=='B');
    CHECK(!fclose(f) && !sem_post(&release) && !pthread_join(t,NULL));
    CHECK(!sem_destroy(&parked) && !sem_destroy(&release));
    return write(1,row,sizeof row)!=sizeof row;
}
