#include <limits.h>
#include <stdint.h>
#include <inttypes.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>
#include <pthread.h>
#include <threads.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/un.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/epoll.h>
#include <sys/poll.h>
#include <sys/uio.h>

_Static_assert(sizeof(struct iovec)==16 && offsetof(struct iovec,iov_len)==8, "scatter vector");
_Static_assert(sizeof(struct msghdr)==56 && _Alignof(struct msghdr)==8 &&
               offsetof(struct msghdr,msg_name)==0 && offsetof(struct msghdr,msg_namelen)==8 &&
               offsetof(struct msghdr,msg_iov)==16 && offsetof(struct msghdr,msg_iovlen)==24 &&
               offsetof(struct msghdr,msg_control)==32 && offsetof(struct msghdr,msg_controllen)==40 &&
               offsetof(struct msghdr,msg_flags)==48, "message");
_Static_assert(sizeof(struct cmsghdr)==16 && _Alignof(struct cmsghdr)==8 &&
               offsetof(struct cmsghdr,cmsg_level)==8 && offsetof(struct cmsghdr,cmsg_type)==12, "control");
_Static_assert(CMSG_LEN(0)==16 && CMSG_LEN(1)==17 && CMSG_SPACE(1)==24 && CMSG_SPACE(9)==32,
               "ancillary alignment");

_Static_assert(sizeof(struct sockaddr)==16 && sizeof(socklen_t)==4 && sizeof(sa_family_t)==2, "socket");
_Static_assert(sizeof(struct sockaddr_storage)==128 && _Alignof(struct sockaddr_storage)==8, "storage");
_Static_assert(sizeof(struct sockaddr_in)==16 && offsetof(struct sockaddr_in,sin_addr)==4, "IPv4");
_Static_assert(sizeof(struct in6_addr)==16 && _Alignof(struct in6_addr)==4, "IPv6 address");
_Static_assert(sizeof(struct sockaddr_in6)==28 && offsetof(struct sockaddr_in6,sin6_scope_id)==24, "IPv6");
_Static_assert(sizeof(struct sockaddr_un)==110 && offsetof(struct sockaddr_un,sun_path)==2, "Unix");
_Static_assert(sizeof(nfds_t)==8 && sizeof(struct pollfd)==8 && offsetof(struct pollfd,revents)==6, "poll");
_Static_assert(sizeof(fd_set)==128 && FD_SETSIZE==1024 && _Alignof(fd_set)==8, "descriptor set");
_Static_assert(sizeof(struct epoll_event)==12 && offsetof(struct epoll_event,data)==4 &&
               _Alignof(struct epoll_event)==1 && sizeof(epoll_data_t)==8, "packed epoll");

_Static_assert(sizeof(pthread_rwlock_t)==8 && _Alignof(pthread_rwlock_t)==4, "read-write lock");
_Static_assert(sizeof(pthread_barrier_t)==16 && offsetof(pthread_barrier_t,__count)==8, "barrier");
_Static_assert(sizeof(pthread_spinlock_t)==4 && _Alignof(pthread_spinlock_t)==4, "spin lock");
_Static_assert(sizeof(sem_t)==16 && _Alignof(sem_t)==8 && offsetof(sem_t,__shared)==8, "semaphore");
_Static_assert(sizeof(mtx_t)==40 && sizeof(cnd_t)==32 && sizeof(once_flag)==4, "C threads");
_Static_assert(sizeof(atomic_flag)==1 && ATOMIC_POINTER_LOCK_FREE==2, "flag and pointers");
_Static_assert(_Alignof(atomic_uint_least16_t)==2 && _Alignof(atomic_long)==8, "atomic alignment");

_Static_assert(sizeof(pthread_mutex_t)==40 && _Alignof(pthread_mutex_t)==8, "private mutex");
_Static_assert(sizeof(pthread_cond_t)==32 && _Alignof(pthread_cond_t)==8, "condition queue");
_Static_assert(sizeof(pthread_once_t)==4, "once control");

#define TYPE(T, U) _Static_assert(_Generic((T)0, U: 1, default: 0), #T)
TYPE(ptrdiff_t, long);
TYPE(size_t, unsigned long);
TYPE(ssize_t, long);
TYPE(off_t, long);
TYPE(int8_t, signed char);
TYPE(uint16_t, unsigned short);
TYPE(int32_t, int);
TYPE(int64_t, long);
TYPE(uintptr_t, unsigned long);
TYPE(intmax_t, long);
TYPE(wchar_t, int);
_Static_assert(INT_MIN == (-2147483647 - 1) && CHAR_BIT == 8, "limits");
_Static_assert(INT64_MIN == LONG_MIN && UINT64_MAX == SIZE_MAX, "LP64");
_Static_assert(ULLONG_MAX == UINTMAX_C(18446744073709551615), "constant suffix");
_Static_assert(sizeof(UINT32_C(1)) == 4 && sizeof(INT64_C(2)) == 8, "width");
_Static_assert(_Alignof(max_align_t) == 16 && sizeof(max_align_t) == 32, "max alignment");
struct sample { int i; max_align_t data; };
_Static_assert(offsetof(struct sample, data) == 16, "field layout");
_Static_assert(sizeof("%" PRId64) == 4, "long decimal format");
_Static_assert(true && !false, "boolean constants");
int main(void) { return 0; }
