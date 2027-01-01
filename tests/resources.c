#define _GNU_SOURCE
#include <errno.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

int main(void) {
    CHECK(getpid()>0 && getsid(0)>0 && getpgrp()==getpgid(0));
    CHECK(getuid()==geteuid() && getgid()==getegid());
    int n=getgroups(0,NULL);
    CHECK(n>=0);
    gid_t *groups=calloc((size_t)n+1,sizeof(*groups));
    CHECK(groups && getgroups(n,groups)==n);
    free(groups);
    struct rusage usage;
    struct rlimit old;
    CHECK(!getrusage(RUSAGE_SELF,&usage) && usage.ru_utime.tv_usec<1000000);
    CHECK(!getrlimit(RLIMIT_NOFILE,&old) && old.rlim_cur>=8);
    CHECK(sysconf(_SC_OPEN_MAX)==(long)old.rlim_cur && sysconf(_SC_PAGESIZE)==4096);
    CHECK(sysconf(_SC_CLK_TCK)==100 && sysconf(_SC_NPROCESSORS_ONLN)>0);
    CHECK(sysconf(_SC_PHYS_PAGES)>0 && sysconf(_SC_AVPHYS_PAGES)>0);
    pid_t child=fork();
    CHECK(child>=0);
    if (!child) {
        struct rlimit lim={8,8};
        if (setrlimit(RLIMIT_NOFILE,&lim) || sysconf(_SC_OPEN_MAX)!=8) _exit(50);
        if (geteuid()!=0 && (!setrlimit(RLIMIT_NOFILE,&old) || errno!=EPERM)) _exit(51);
        if (seteuid(getuid()) || setegid(getgid())) _exit(52);
        if (getuid()!=0 && (!setuid(0) || errno!=EPERM)) _exit(53);
        if (setgid(getgid()) || setsid()<0 || getpgrp()!=getpid()) _exit(54);
        _exit(0);
    }
    int status;
    CHECK(waitpid(child,&status,0)==child && status==0 && sysconf(_SC_OPEN_MAX)==(long)old.rlim_cur);
    CHECK(isatty(0) && !isatty(1) && errno==ENOTTY);
    struct termios t, saved, actual;
    CHECK(!tcgetattr(0,&saved));
    t=saved;
    cfmakeraw(&t);
    CHECK(!cfsetispeed(&t,B9600) && !cfsetospeed(&t,B9600));
    CHECK(!tcsetattr(0,TCSANOW,&t) && !tcgetattr(0,&actual));
    CHECK(!(actual.c_lflag & (ECHO|ICANON|ISIG)) && actual.c_cc[VMIN]==1 && actual.c_cc[VTIME]==0);
    CHECK(cfgetispeed(&actual)==B9600 && cfgetospeed(&actual)==B9600);
    CHECK(!tcdrain(0) && !tcflush(0,TCIOFLUSH));
    CHECK(!tcflow(0,TCOOFF) && !tcflow(0,TCOON) && !tcsendbreak(0,0));
    CHECK(tcflow(1,TCOON)<0 && errno==ENOTTY);
    CHECK(tcsendbreak(-1,0)<0 && errno==EBADF);
    CHECK(!tcsetattr(0,TCSAFLUSH,&saved) && !tcgetattr(0,&actual) && actual.c_lflag==saved.c_lflag);
    CHECK(tcsetattr(0,99,&saved)<0 && errno==EINVAL);
    CHECK(!isatty(-1) && errno==EBADF);
    return 0;
}
