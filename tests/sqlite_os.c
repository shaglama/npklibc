/* Linux and Unix interfaces needed by the SQLite engine and shell. */
#define _GNU_SOURCE
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <utime.h>
#include <memory.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdlib.h>

#define CHECK(c) do { if (!(c)) _Exit(__LINE__); } while (0)

static void mappings(void)
{
    size_t n=(size_t)sysconf(_SC_PAGESIZE);
    int flags=MAP_ANONYMOUS|MAP_PRIVATE;
    unsigned char *p=mmap(NULL,n,PROT_READ|PROT_WRITE,flags,-1,0);
    CHECK(p!=MAP_FAILED);
    memset(p,0x63,n);
    unsigned char *q=mremap(p,n,2*n,MREMAP_MAYMOVE);
    CHECK(q!=MAP_FAILED && q[0]==0x63 && q[n-1]==0x63 && q[n]==0);
    q[n]=0xab;
    void *dest=mmap(NULL,2*n,PROT_NONE,flags,-1,0);
    CHECK(dest!=MAP_FAILED);
    p=mremap(q,2*n,2*n,MREMAP_MAYMOVE|MREMAP_FIXED,dest);
    CHECK(p==dest && p[0]==0x63 && p[n]==0xab);
    CHECK(mremap(p,2*n,n,0)==p && p[n-1]==0x63);
    errno=0;
    CHECK(mremap(p+1,n,n,MREMAP_MAYMOVE)==MAP_FAILED && errno==EINVAL);
    CHECK(!munmap(p,n));
}

static void controls(void)
{
    int fd[2],n=-1,on=1;
    CHECK(!pipe(fd) && write(fd[1],"data",4)==4);
    CHECK(ioctl(fd[0],FIONREAD,&n)==0 && n==4);
    CHECK(!ioctl(fd[0],FIONBIO,&on) && (fcntl(fd[0],F_GETFL)&O_NONBLOCK));
    CHECK(!ioctl(fd[0],FIOCLEX) && fcntl(fd[0],F_GETFD)==FD_CLOEXEC);
    CHECK(!ioctl(fd[0],FIONCLEX) && fcntl(fd[0],F_GETFD)==0);
    CHECK(!close(fd[0]) && !close(fd[1]));
    errno=0;
    CHECK(ioctl(-1,FIONREAD,&n)==-1 && errno==EBADF);
}

static void times(void)
{
    struct stat st;
    struct utimbuf sec={1000000000,1000000001};
    struct timeval us[2]={{1000000002,123456},{1000000003,999999}};
    int fd=open("clock",O_CREAT|O_EXCL|O_WRONLY,0600);
    CHECK(fd>=0 && !close(fd));
    CHECK(!utime("clock",&sec) && !stat("clock",&st));
    CHECK(st.st_atime==sec.actime && st.st_mtime==sec.modtime && !st.st_mtim.tv_nsec);
    CHECK(!utimes("clock",us) && !stat("clock",&st));
    CHECK(st.st_atime==us[0].tv_sec && st.st_atim.tv_nsec==123456000);
    CHECK(st.st_mtime==us[1].tv_sec && st.st_mtim.tv_nsec==999999000);
    us[1].tv_usec=1000000;
    errno=0;
    CHECK(utimes("clock",us)==-1 && errno==EINVAL);
    CHECK(!utime("clock",NULL) && !utimes("clock",NULL) && !unlink("clock"));
    errno=0;
    CHECK(utime("clock",&sec)==-1 && errno==ENOENT);
}

int main(void)
{
    mappings();
    controls();
    times();
    return 0;
}
