#include <stddef.h>
#include <sys/socket.h>
#include <unistd.h>
#include <limits.h>
#include <sys/uio.h>
_Static_assert(sizeof(&readv)==8 && sizeof(&writev)==8 && sizeof(&recvmsg)==8 && sizeof(&sendmsg)==8, "vectors");
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || _POSIX_C_SOURCE >= 200809L || _XOPEN_SOURCE >= 500
_Static_assert(sizeof(&pread)==8 && sizeof(&pwrite)==8 && IOV_MAX==1024, "positioned I/O");
#else
int pread, pwrite;
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || defined(_BSD_SOURCE)
_Static_assert(sizeof(&preadv)==8 && sizeof(&pwritev)==8, "positioned vectors");
#else
int preadv, pwritev;
#endif
#ifdef _GNU_SOURCE
_Static_assert(sizeof(struct mmsghdr)==64 && offsetof(struct mmsghdr,msg_len)==56, "batch stride");
_Static_assert(sizeof(struct ucred)==12 && sizeof(&sendmmsg)==8 && sizeof(&recvmmsg)==8, "batch calls");
_Static_assert(sizeof(&preadv2)==8 && sizeof(&pwritev2)==8 && RWF_APPEND==16, "per-call flags");
#else
int sendmmsg, recvmmsg, preadv2, pwritev2;
#if defined(SCM_CREDENTIALS) || defined(RWF_APPEND)
#error GNU message and vector extensions leaked
#endif
#endif
#if defined(_GNU_SOURCE) || defined(_LARGEFILE64_SOURCE)
_Static_assert(sizeof(off64_t)==8 && sizeof(&pread64)==8 && sizeof(&pwrite64)==8 && sizeof(&preadv64)==8 &&
               sizeof(&pwritev64)==8 && sizeof(&preadv64v2)==8 && sizeof(&pwritev64v2)==8, "large files");
#else
int off64_t, pread64, pwrite64, preadv64, pwritev64, preadv64v2, pwritev64v2;
#endif
