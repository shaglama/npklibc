#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <semaphore.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"named line %d errno %d\n",__LINE__,errno); _Exit(1); } } while (0)

int main(int argc,char **argv)
{
    CHECK(argc==2);
    const char *name=argv[1];
    char memory[96];
    snprintf(memory,sizeof memory,"%s-mem",name);
    int create=O_CREAT|O_EXCL;
    CHECK(sem_open(name,0)==SEM_FAILED && errno==ENOENT);
    sem_t *s=sem_open(name,create,0600,2u);
    CHECK(s!=SEM_FAILED);
    CHECK(sem_open(name,create,0600,1u)==SEM_FAILED && errno==EEXIST);
    sem_t *again=sem_open(name,O_CREAT,0600,8u);
    CHECK(again==s);
    int value;
    CHECK(!sem_getvalue(again,&value) && value==2);
    CHECK(!sem_wait(s) && !sem_wait(again));
    CHECK(sem_trywait(s)==-1 && errno==EAGAIN);
    CHECK(!sem_close(again));
    int fd=shm_open(memory,create|O_RDWR,0600);
    CHECK(fd>=0 && (fcntl(fd,F_GETFD)&FD_CLOEXEC));
    CHECK(shm_open(memory,create|O_RDWR,0600)<0 && errno==EEXIST);
    struct stat st;
    CHECK(!fstat(fd,&st) && st.st_size==0 && !ftruncate(fd,4096));
    int *p=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    CHECK(p!=MAP_FAILED && *p==0 && !close(fd));
    *p=17;
    pid_t pid=fork();
    CHECK(pid>=0);
    if (!pid) {
        CHECK(!sem_close(s) && !munmap(p,4096));
        int other=shm_open(memory,O_RDWR,0);
        CHECK(other>=0);
        int *q=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_SHARED,other,0);
        CHECK(q!=MAP_FAILED && *q==17 && !close(other));
        sem_t *t=sem_open(name,0);
        CHECK(t!=SEM_FAILED);
        *q=91;
        CHECK(!sem_post(t) && !sem_close(t) && !munmap(q,4096));
        _Exit(0);
    }
    struct timespec until;
    CHECK(!clock_gettime(CLOCK_REALTIME,&until));
    until.tv_sec+=8;
    CHECK(!sem_timedwait(s,&until) && *p==91);
    int status;
    CHECK(waitpid(pid,&status,0)==pid && status==0);
    CHECK(!shm_unlink(memory) && !sem_unlink(name));
    CHECK(shm_open(memory,O_RDONLY,0)<0 && errno==ENOENT);
    CHECK(sem_open(name,0)==SEM_FAILED && errno==ENOENT);
    fd=shm_open(memory,create|O_RDWR,0600);
    CHECK(fd>=0 && !fstat(fd,&st) && st.st_size==0 && *p==91);
    CHECK(!close(fd) && !shm_unlink(memory) && !munmap(p,4096));
    sem_t *fresh=sem_open(name,create,0600,5u);
    CHECK(fresh!=SEM_FAILED && fresh!=s);
    CHECK(!sem_getvalue(s,&value) && !value);
    CHECK(!sem_getvalue(fresh,&value) && value==5);
    CHECK(!sem_close(fresh) && !sem_close(s) && !sem_unlink(name));
    CHECK(sem_open(name,create,0600,(unsigned)SEM_VALUE_MAX+1u)==SEM_FAILED && errno==EINVAL);
    CHECK(sem_open(name,0)==SEM_FAILED && errno==ENOENT);
#ifdef NPK
    CHECK(shm_open("/..",O_RDONLY,0)==-1 && errno==EINVAL);
    CHECK(sem_open("/bad/name",0)==SEM_FAILED && errno==EINVAL);
    char longname[257];
    memset(longname,'x',256);
    longname[0]='/'; longname[256]=0;
    CHECK(sem_open(longname,0)==SEM_FAILED && errno==ENAMETOOLONG);
    CHECK(sem_close(SEM_FAILED)<0 && errno==EINVAL);
    int ready[2];
    CHECK(!pipe(ready));
    pid=fork();
    CHECK(pid>=0);
    if (!pid) {
        char start;
        CHECK(read(ready[0],&start,1)==1);
        sem_t *race=sem_open(name,O_CREAT,0600,0u);
        CHECK(race!=SEM_FAILED && !sem_post(race) && !sem_close(race));
        _Exit(0);
    }
    CHECK(write(ready[1],"x",1)==1);
    sem_t *race=sem_open(name,O_CREAT,0600,0u);
    CHECK(race!=SEM_FAILED && !sem_post(race));
    CHECK(waitpid(pid,&status,0)==pid && !status);
    CHECK(!sem_trywait(race) && !sem_trywait(race));
    CHECK(sem_trywait(race)<0 && errno==EAGAIN);
    CHECK(!sem_unlink(name) && !sem_close(race));
    CHECK(!close(ready[0]) && !close(ready[1]));
    /* Keep old inodes live across 256 recreations of a single name. */
    sem_t *held[256];
    for (int i=0;i<256;i++) {
        held[i]=sem_open(name,create,0600,(unsigned)i);
        CHECK(held[i]!=SEM_FAILED && !sem_unlink(name));
    }
    CHECK(sem_open(name,create,0600,0u)==SEM_FAILED && errno==EMFILE);
    CHECK(sem_open(name,0)==SEM_FAILED && errno==ENOENT);
    for (int i=0;i<256;i++) {
        int tokens;
        CHECK(!sem_getvalue(held[i],&tokens) && tokens==i && !sem_close(held[i]));
    }
    race=sem_open(name,create,0600,1u);
    CHECK(race!=SEM_FAILED && !sem_close(race) && !sem_unlink(name));
    struct rlimit lim={3,3};
    CHECK(!setrlimit(RLIMIT_NOFILE,&lim));
    CHECK(sem_open(name,create,0600,0u)==SEM_FAILED && errno==EMFILE);
    CHECK(shm_open(memory,create|O_RDWR,0600)<0 && errno==EMFILE);
#endif
    printf("shared 17 91 replacement %d\n",value);
    return 0;
}
