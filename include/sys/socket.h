#ifndef NPKLIBC_SYS_SOCKET_H
#define NPKLIBC_SYS_SOCKET_H
#include <bits/features.h>
#include <bits/null.h>
#include <sys/types.h>
#include <bits/iovec.h>
__NPK_BEGIN

typedef unsigned int socklen_t;
typedef unsigned short sa_family_t;
struct sockaddr { sa_family_t sa_family; char sa_data[14]; };
struct sockaddr_storage {
    sa_family_t ss_family;
    unsigned char __padding[118];
    unsigned long __align;
};
struct linger { int l_onoff, l_linger; };

/* Linux x86-64 uses native word lengths for the vector and control
   buffers, including cmsg_len. Address lengths remain socklen_t. */
struct msghdr {
    void *msg_name;
    socklen_t msg_namelen;
    struct iovec *msg_iov;
    size_t msg_iovlen;
    void *msg_control;
    size_t msg_controllen;
    int msg_flags;
};
struct cmsghdr {
    size_t cmsg_len;
    int cmsg_level;
    int cmsg_type;
};

#define CMSG_ALIGN(n) (((size_t)(n)+sizeof(size_t)-1) & ~(sizeof(size_t)-1))
#define CMSG_LEN(n) (sizeof(struct cmsghdr)+(size_t)(n))
#define CMSG_SPACE(n) (sizeof(struct cmsghdr)+CMSG_ALIGN(n))
#define CMSG_DATA(c) ((unsigned char *)(c)+sizeof(struct cmsghdr))

static inline struct cmsghdr *__npk_cmsg_first(const struct msghdr *m)
{
    return m->msg_controllen>=sizeof(struct cmsghdr) ? (struct cmsghdr *)m->msg_control : NULL;
}

static inline struct cmsghdr *__npk_cmsg_next(const struct msghdr *m, const struct cmsghdr *c)
{
    /* Check the current header before reading its length. Reserve room
       for the next header before aligning, so even SIZE_MAX cannot wrap. */
    size_t base=(size_t)m->msg_control, at=(size_t)c, size=m->msg_controllen;
    if (!base || at<base || at-base>size) return NULL;
    size_t left=size-(at-base);
    if (left<sizeof *c) return NULL;
    size_t n=c->cmsg_len;
    if (n<sizeof *c || n>left-sizeof *c) return NULL;
    size_t step=CMSG_ALIGN(n);
    if (step>left-sizeof *c) return NULL;
    return (struct cmsghdr *)((unsigned char *)m->msg_control+(at-base)+step);
}
#define CMSG_FIRSTHDR(m) __npk_cmsg_first(m)
#define CMSG_NXTHDR(m,c) __npk_cmsg_next((m),(c))
#define SCM_RIGHTS 1
#if __NPK_GNU
#include <bits/timespec.h>
struct mmsghdr { struct msghdr msg_hdr; unsigned int msg_len; };
struct ucred { pid_t pid; uid_t uid; gid_t gid; };
#define SCM_CREDENTIALS 2
#endif

#define AF_UNSPEC 0
#define AF_UNIX 1
#define AF_LOCAL AF_UNIX
#define AF_INET 2
#define AF_INET6 10
#define AF_NETLINK 16
#define AF_PACKET 17
#define PF_UNSPEC AF_UNSPEC
#define PF_UNIX AF_UNIX
#define PF_LOCAL AF_LOCAL
#define PF_INET AF_INET
#define PF_INET6 AF_INET6
#define PF_NETLINK AF_NETLINK
#define PF_PACKET AF_PACKET

#define SOCK_STREAM 1
#define SOCK_DGRAM 2
#define SOCK_RAW 3
#define SOCK_RDM 4
#define SOCK_SEQPACKET 5
#define SOCK_NONBLOCK 04000
#define SOCK_CLOEXEC 02000000
#define SOMAXCONN 4096
#define SHUT_RD 0
#define SHUT_WR 1
#define SHUT_RDWR 2

#define SOL_IP 0
#define SOL_SOCKET 1
#define SO_DEBUG 1
#define SO_REUSEADDR 2
#define SO_TYPE 3
#define SO_ERROR 4
#define SO_DONTROUTE 5
#define SO_BROADCAST 6
#define SO_SNDBUF 7
#define SO_RCVBUF 8
#define SO_KEEPALIVE 9
#define SO_OOBINLINE 10
#define SO_PRIORITY 12
#define SO_LINGER 13
#define SO_REUSEPORT 15
#define SO_PASSCRED 16
#define SO_PEERCRED 17
#define SO_RCVLOWAT 18
#define SO_SNDLOWAT 19
#define SO_RCVTIMEO 20
#define SO_SNDTIMEO 21
#define SO_BINDTODEVICE 25
#define SO_TIMESTAMP 29
#define SCM_TIMESTAMP SO_TIMESTAMP
#define SO_ACCEPTCONN 30
#define SO_TIMESTAMPNS 35
#define SCM_TIMESTAMPNS SO_TIMESTAMPNS
#define SO_PROTOCOL 38
#define SO_DOMAIN 39

#define MSG_OOB 1
#define MSG_PEEK 2
#define MSG_DONTROUTE 4
#define MSG_CTRUNC 8
#define MSG_TRUNC 32
#define MSG_DONTWAIT 64
#define MSG_EOR 128
#define MSG_WAITALL 256
#define MSG_CONFIRM 2048
#define MSG_ERRQUEUE 8192
#define MSG_NOSIGNAL 16384
#define MSG_MORE 32768
#define MSG_WAITFORONE 65536
#define MSG_FASTOPEN 0x20000000
#define MSG_CMSG_CLOEXEC 0x40000000

int socket(int, int, int);
int socketpair(int, int, int, int [2]);
int bind(int, const struct sockaddr *, socklen_t);
int listen(int, int);
int connect(int, const struct sockaddr *, socklen_t);
int accept(int, struct sockaddr *__restrict, socklen_t *__restrict);
#if __NPK_GNU || __NPK_POSIX(202405L) || __NPK_XOPEN(800)
int accept4(int, struct sockaddr *__restrict, socklen_t *__restrict, int);
#endif
int getsockname(int, struct sockaddr *__restrict, socklen_t *__restrict);
int getpeername(int, struct sockaddr *__restrict, socklen_t *__restrict);
int getsockopt(int, int, int, void *__restrict, socklen_t *__restrict);
int setsockopt(int, int, int, const void *, socklen_t);
ssize_t send(int, const void *, size_t, int);
ssize_t recv(int, void *, size_t, int);
ssize_t sendto(int, const void *, size_t, int, const struct sockaddr *, socklen_t);
ssize_t recvfrom(int, void *__restrict, size_t, int, struct sockaddr *__restrict, socklen_t *__restrict);
ssize_t sendmsg(int, const struct msghdr *, int);
ssize_t recvmsg(int, struct msghdr *, int);
#if __NPK_GNU
int sendmmsg(int, struct mmsghdr *, unsigned int, int);
int recvmmsg(int, struct mmsghdr *, unsigned int, int, struct timespec *);
#endif
int shutdown(int, int);
int sockatmark(int);
__NPK_END
#endif
