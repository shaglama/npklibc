/* Count lines, ASCII words and bytes in parallel. Each worker owns one
   descriptor and one result. Only main touches stdio, after joining. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

struct counts {
    const char *path;
    unsigned long lines, words, bytes;
    int error;
};

static void *count(void *arg)
{
    struct counts *c=arg;
    int fd=open(c->path,O_RDONLY);
    if (fd<0) { c->error=errno; return c; }
    unsigned char buf[8192];
    int in_word=0;
    for (;;) {
        ssize_t n=read(fd,buf,sizeof buf);
        if (n<0 && errno==EINTR) continue;
        if (n<0) c->error=errno;
        if (n<=0) break;
        c->bytes+=(unsigned long)n;
        for (ssize_t i=0;i<n;i++) {
            unsigned char b=buf[i];
            c->lines+=b=='\n';
            int space=b==' ' || (b>='\t' && b<='\r');
            if (!space && !in_word) c->words++;
            in_word=!space;
        }
    }
    if (close(fd)<0 && !c->error) c->error=errno;
    return c;
}

int main(int argc, char **argv)
{
    if (argc<2) { fputs("usage: pcount FILE...\n",stderr); return 2; }
    int status=0;
    for (int base=1;base<argc;) {
        struct counts items[8]={0};
        pthread_t ids[8];
        int started[8]={0};
        int n=argc-base<8 ? argc-base : 8;
        for (int i=0;i<n;i++) {
            items[i].path=argv[base+i];
            if (pthread_create(&ids[i],NULL,count,&items[i])) {
                /* No thread was created. Handle this file synchronously. */
                count(&items[i]);
            } else started[i]=1;
        }
        for (int i=0;i<n;i++) {
            if (started[i] && pthread_join(ids[i],NULL)) _exit(2);
        }
        for (int i=0;i<n;i++) {
            struct counts *c=&items[i];
            if (c->error) {
                fprintf(stderr,"%s: error %d\n",c->path,c->error);
                status=1;
            } else if (printf("%lu %lu %lu %s\n",c->lines,c->words,c->bytes,c->path)<0) {
                return 2;
            }
        }
        base+=n;
    }
    return fflush(stdout) ? 2 : status;
}
