#define _GNU_SOURCE
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)
static FILE *f;
static sem_t ready;
static void *contend(void *arg)
{
    (void)arg;
    CHECK(ftrylockfile(f)!=0);
    CHECK(!sem_post(&ready));
    CHECK(fputs("after",f)>=0);
    return NULL;
}

#ifdef NPK
static void *reader(void *arg)
{
    (void)arg;
    CHECK(!sem_post(&ready));
    fgetc(f);
    return NULL;
}
#endif

int main(void)
{
    f=tmpfile();
    CHECK(f && !sem_init(&ready,0,0));
    pthread_t t;
    flockfile(f);
    CHECK(!ftrylockfile(f));
    funlockfile(f);
    CHECK(!pthread_create(&t,NULL,contend,NULL));
    CHECK(!sem_wait(&ready));
    struct timespec delay={0,5000000};
    CHECK(!nanosleep(&delay,NULL));
    CHECK(!ftell(f) && putc_unlocked('!',f)=='!');
    funlockfile(f);
    CHECK(!pthread_join(t,NULL) && ftell(f)==6);
    rewind(f);
    CHECK(fgetc(f)=='!' && fgetc(f)=='a');
    CHECK(!fclose(f));
#ifdef NPK
    int fd[2];
    CHECK(!pipe(fd));
    f=fdopen(fd[0],"r");
    CHECK(f && !pthread_create(&t,NULL,reader,NULL));
    CHECK(!sem_wait(&ready) && !nanosleep(&delay,NULL));
    CHECK(!pthread_cancel(t));
    void *v;
    CHECK(!pthread_join(t,&v) && v==PTHREAD_CANCELED);
    CHECK(!ftrylockfile(f));
    funlockfile(f);
    clearerr(f);
    CHECK(write(fd[1],"Q",1)==1 && fgetc(f)=='Q');
    CHECK(!fclose(f) && !close(fd[1]));
#endif
    CHECK(!sem_destroy(&ready));
    return 0;
}
