#define _GNU_SOURCE
#include <sys/uio.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define CHECK(e) do { if (!(e)) _Exit(__LINE__); } while (0)
enum { N=4, ROUNDS=128, PAYLOAD=509 };
static int p[2],file;
static pthread_barrier_t start;

static void *worker(void *v)
{
    int id=*(int *)v;
    unsigned char head[3], data[PAYLOAD], copy[512];
    struct iovec out[2]={{head,3},{data,sizeof data}}, in[2]={{copy,128},{copy+128,384}};
    int status=pthread_barrier_wait(&start);
    CHECK(!status || status==PTHREAD_BARRIER_SERIAL_THREAD);
    for (int i=0;i<ROUNDS;i++) {
        head[0]=id;
        head[1]=i;
        head[2]=0xff;
        memset(data,id*31+i,sizeof data);
        off_t pos=(i*N+id)*512;
        CHECK(pwritev(file,out,2,pos)==512);
        CHECK(preadv(file,in,2,pos)==512);
        CHECK(!memcmp(copy,head,3) && !memcmp(copy+3,data,sizeof data));
        CHECK(lseek(file,0,SEEK_CUR)==77);
        /* Each record is smaller than PIPE_BUF and must stay intact. */
        CHECK(writev(p[1],out,2)==512);
    }
    return v;
}

int main(void)
{
    pthread_t t[N];
    int ids[N],next[N]={0};
    file=open("records",O_RDWR|O_CREAT|O_EXCL,0600);
    CHECK(file>=0 && !unlink("records") && lseek(file,77,SEEK_SET)==77);
    CHECK(!pipe(p) && !pthread_barrier_init(&start,NULL,N));
    for (int i=0;i<N;i++) {
        ids[i]=i;
        CHECK(!pthread_create(&t[i],NULL,worker,&ids[i]));
    }
    for (int i=0;i<N*ROUNDS;i++) {
        unsigned char header[3],payload[PAYLOAD];
        struct iovec in[2]={{header,sizeof header},{payload,sizeof payload}};
        CHECK(readv(p[0],in,2)==512);
        int id=header[0],seq=header[1];
        CHECK(id<N && seq==next[id]++ && header[2]==0xff);
        for (int j=0;j<PAYLOAD;j++) CHECK(payload[j]==id*31+seq);
    }
    for (int i=0;i<N;i++) CHECK(next[i]==ROUNDS && !pthread_join(t[i],NULL));
    CHECK(!pthread_barrier_destroy(&start) && !close(p[0]) && !close(p[1]));
    CHECK(lseek(file,0,SEEK_CUR)==77 && lseek(file,0,SEEK_END)==N*ROUNDS*512);
    CHECK(!close(file));
    return 0;
}
