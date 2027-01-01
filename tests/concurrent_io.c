/* Race new descriptor queues and reuse them from different submitters.
   Each thread owns its file range and all buffers stay live until return. */
#define _GNU_SOURCE
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"concurrent I/O line %d errno %d\n",__LINE__,errno); _Exit(1); } } while (0)

enum { WORKERS=8, ROUNDS=32, BLOCK=257 };
static int files[WORKERS];
static pthread_barrier_t start;

static void together(void) {
    int rc=pthread_barrier_wait(&start);
    CHECK(!rc || rc==PTHREAD_BARRIER_SERIAL_THREAD);
}

static void *worker(void *arg) {
    int slot=*(int *)arg;
    unsigned char data[BLOCK], copy[BLOCK];
    for (int round=0;round<ROUNDS;round++) {
        /* Alternate one shared descriptor, all eight and four pairs. */
        int file=files[round%3==0 ? 0 : round%3==1 ? slot : slot/2];
        off_t where=(off_t)slot*BLOCK;
        memset(data,round*WORKERS+slot,BLOCK);
        memset(copy,0xff,BLOCK);
        struct aiocb write_cb={0}, read_cb={0};
        write_cb.aio_fildes=file;
        write_cb.aio_offset=where;
        write_cb.aio_buf=data;
        write_cb.aio_nbytes=BLOCK;
        write_cb.aio_sigevent.sigev_notify=SIGEV_NONE;
        read_cb.aio_fildes=file;
        read_cb.aio_offset=where;
        read_cb.aio_buf=copy;
        read_cb.aio_nbytes=BLOCK;
        read_cb.aio_lio_opcode=LIO_READ;
        read_cb.aio_sigevent.sigev_notify=SIGEV_NONE;
        together();
        CHECK(!aio_write(&write_cb));
        const struct aiocb *waitset[]={&write_cb};
        struct timespec limit={5,0};
        while (aio_error(&write_cb)==EINPROGRESS)
            CHECK(!aio_suspend(waitset,1,&limit) || errno==EINTR);
        CHECK(!aio_error(&write_cb) && aio_return(&write_cb)==BLOCK);
        struct aiocb *list[]={&read_cb};
        CHECK(!lio_listio(LIO_WAIT,list,1,NULL));
        CHECK(!aio_error(&read_cb) && aio_return(&read_cb)==BLOCK);
        CHECK(!memcmp(copy,data,BLOCK));
        if (round==ROUNDS/2) {
            struct timespec pause={0,100000000};
            CHECK(!nanosleep(&pause,NULL));
        }
    }
    return arg;
}

int main(void) {
    pthread_t threads[WORKERS];
    int indices[WORKERS];
    files[0]=open("parallel",O_CREAT|O_EXCL|O_RDWR,0600);
    CHECK(files[0]>=0 && !unlink("parallel"));
    for (int i=1;i<WORKERS;i++) {
        files[i]=dup(files[0]);
        CHECK(files[i]>=0);
    }
    CHECK(!pthread_barrier_init(&start,NULL,WORKERS));
    for (int i=0;i<WORKERS;i++) {
        indices[i]=i;
        CHECK(!pthread_create(&threads[i],NULL,worker,&indices[i]));
    }
    for (int i=0;i<WORKERS;i++) {
        void *ret;
        CHECK(!pthread_join(threads[i],&ret) && ret==&indices[i]);
    }
    CHECK(!pthread_barrier_destroy(&start));
    CHECK(lseek(files[0],0,SEEK_CUR)==0);
    CHECK(lseek(files[0],0,SEEK_END)==WORKERS*BLOCK);
    for (int i=0;i<WORKERS;i++) CHECK(!close(files[i]));
    printf("%d transfers, %d bytes\n",2*WORKERS*ROUNDS,WORKERS*BLOCK);
    return 0;
}
