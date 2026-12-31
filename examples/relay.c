/* Echo standard input through a local stream. Drain replies even while
   an earlier write is waiting for space in the socket buffer. */
#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static int write_all(int fd, const char *p, size_t left)
{
    while (left) {
        ssize_t n=write(fd,p,left);
        if (n<0 && errno==EINTR) continue;
        if (n<=0) return 1;
        p+=n;
        left-=n;
    }
    return 0;
}

static int echo(int fd)
{
    char buf[4096];
    for (;;) {
        ssize_t n=recv(fd,buf,sizeof buf,0);
        if (n<0 && errno==EINTR) continue;
        if (n==0) return 0;
        if (n<0 || write_all(fd,buf,n)) return 1;
    }
}

static int relay(int fd)
{
    char input[65536], reply[4096];
    size_t next=0, end=0;
    int finished=0;
    for (;;) {
        struct pollfd p[2]={{finished || next<end ? -1 : STDIN_FILENO,POLLIN,0},
                            {fd,POLLIN|(next<end ? POLLOUT : 0),0}};
        if (poll(p,2,-1)<0) {
            if (errno==EINTR) continue;
            return 1;
        }
        if (p[0].revents) {
            ssize_t n=read(STDIN_FILENO,input,sizeof input);
            if (n<0 && errno==EINTR) continue;
            if (n<0) return 1;
            if (!n) {
                if (shutdown(fd,SHUT_WR)) return 1;
                finished=1;
            }
            next=0;
            end=n;
        }
        if (p[1].revents&(POLLERR|POLLNVAL)) return 1;
        if (p[1].revents&(POLLIN|POLLHUP)) {
            ssize_t n=recv(fd,reply,sizeof reply,MSG_DONTWAIT);
            if (n<0 && (errno==EAGAIN || errno==EINTR)) continue;
            if (!n) return !finished;
            if (n<0 || write_all(STDOUT_FILENO,reply,n)) return 1;
        }
        if (p[1].revents&POLLOUT) {
            ssize_t n=send(fd,input+next,end-next,MSG_DONTWAIT|MSG_NOSIGNAL);
            if (n<0 && (errno==EAGAIN || errno==EINTR)) continue;
            if (n<=0) return 1;
            next+=n;
        }
    }
}

int main(void)
{
    int pair[2], small=2048;
    if (socketpair(AF_UNIX,SOCK_STREAM,0,pair)) return 1;
    for (int i=0;i<2;i++)
        if (setsockopt(pair[i],SOL_SOCKET,SO_SNDBUF,&small,sizeof small)) return 1;
    pid_t child=fork();
    if (child<0) return 1;
    if (!child) {
        close(pair[0]);
        _Exit(echo(pair[1]));
    }
    close(pair[1]);
    int rc=relay(pair[0]), status;
    close(pair[0]);
    while (waitpid(child,&status,0)<0) if (errno!=EINTR) return 1;
    return rc || !WIFEXITED(status) || WEXITSTATUS(status)!=0;
}
