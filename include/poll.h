#ifndef NPKLIBC_POLL_H
#define NPKLIBC_POLL_H
#include <bits/features.h>
__NPK_BEGIN
typedef unsigned long nfds_t;
struct pollfd { int fd; short events, revents; };
#define POLLIN 1
#define POLLPRI 2
#define POLLOUT 4
#define POLLERR 8
#define POLLHUP 16
#define POLLNVAL 32
#define POLLRDNORM 64
#define POLLRDBAND 128
#define POLLWRNORM 256
#define POLLWRBAND 512
#if __NPK_GNU
#define POLLRDHUP 8192
#endif
int poll(struct pollfd *, nfds_t, int);
#if __NPK_GNU || __NPK_POSIX(202405L) || __NPK_XOPEN(800)
#include <bits/sigset.h>
#include <bits/timespec.h>
int ppoll(struct pollfd *, nfds_t, const struct timespec *, const sigset_t *);
#endif
__NPK_END
#endif
