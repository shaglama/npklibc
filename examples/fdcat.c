/* The parent opens each file after fork. The child receives only a
   descriptor and a one-byte tag, with no path to resolve or reopen. */
#define _GNU_SOURCE
#include <sys/socket.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

union control {
    struct cmsghdr align;
    unsigned char bytes[CMSG_SPACE(sizeof(int))];
};

static int handoff(int socket_fd, int fd)
{
    union control control={0};
    struct iovec tag={"F",1};
    struct msghdr msg={.msg_iov=&tag,.msg_iovlen=1,
                       .msg_control=control.bytes,.msg_controllen=sizeof control.bytes};
    struct cmsghdr *h=CMSG_FIRSTHDR(&msg);
    h->cmsg_level=SOL_SOCKET;
    h->cmsg_type=SCM_RIGHTS;
    h->cmsg_len=CMSG_LEN(sizeof fd);
    memcpy(CMSG_DATA(h),&fd,sizeof fd);
    ssize_t n;
    do { n=sendmsg(socket_fd,&msg,MSG_NOSIGNAL); } while (n<0 && errno==EINTR);
    return n!=1;
}

static int copy_file(int fd)
{
    char buffer[16384];
    for (;;) {
        ssize_t n=read(fd,buffer,sizeof buffer);
        if (n<0 && errno==EINTR) continue;
        if (n<=0) return n<0;
        for (ssize_t i=0;i<n;) {
            ssize_t written=write(STDOUT_FILENO,buffer+i,n-i);
            if (written<0 && errno==EINTR) continue;
            if (written<=0) return 1;
            i+=written;
        }
    }
}

static int receive(int socket_fd)
{
    for (;;) {
        union control control={0};
        char ch;
        struct iovec tag={&ch,1};
        struct msghdr msg={.msg_iov=&tag,.msg_iovlen=1,
                           .msg_control=control.bytes,.msg_controllen=sizeof control.bytes};
        ssize_t n=recvmsg(socket_fd,&msg,MSG_CMSG_CLOEXEC);
        if (n<0 && errno==EINTR) continue;
        if (!n) return 0;
        if (n!=1 || ch!='F' || (msg.msg_flags&(MSG_TRUNC|MSG_CTRUNC))) return 1;
        struct cmsghdr *h=CMSG_FIRSTHDR(&msg);
        int fd;
        if (!h || h->cmsg_level!=SOL_SOCKET || h->cmsg_type!=SCM_RIGHTS ||
            h->cmsg_len!=CMSG_LEN(sizeof fd)) return 1;
        memcpy(&fd,CMSG_DATA(h),sizeof fd);
        int failed=copy_file(fd);
        if (close(fd) || failed) return 1;
    }
}

int main(int argc,char **argv)
{
    int pair[2];
    if (argc<2 || socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0,pair)) return 1;
    pid_t child=fork();
    if (child<0) return 1;
    if (!child) {
        close(pair[0]);
        _Exit(receive(pair[1]));
    }
    close(pair[1]);
    int failed=0,status;
    for (int i=1;i<argc && !failed;i++) {
        int fd=open(argv[i],O_RDONLY|O_CLOEXEC);
        if (fd<0) { failed=1; break; }
        failed=handoff(pair[0],fd);
        if (close(fd)) failed=1;
    }
    close(pair[0]);
    while (waitpid(child,&status,0)<0) if (errno!=EINTR) return 1;
    return failed || !WIFEXITED(status) || WEXITSTATUS(status)!=0;
}
