#ifndef NPKLIBC_POLL_H
#define NPKLIBC_POLL_H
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
#ifdef _GNU_SOURCE
#define POLLRDHUP 8192
#endif
int poll(struct pollfd *, nfds_t, int);
#if defined(_GNU_SOURCE) || _POSIX_C_SOURCE >= 202405L || _XOPEN_SOURCE >= 800
#include <signal.h>
#include <bits/timespec.h>
int ppoll(struct pollfd *, nfds_t, const struct timespec *, const sigset_t *);
#endif
#endif
