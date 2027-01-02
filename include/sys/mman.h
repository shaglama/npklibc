#ifndef NPKLIBC_SYS_MMAN_H
#define NPKLIBC_SYS_MMAN_H
#include <bits/features.h>
#include <sys/types.h>
__NPK_BEGIN
#if __NPK_GNU || __NPK_POSIX(202405L)
#include <bits/open_flags.h>
#endif

#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define PROT_EXEC 4
#define MAP_SHARED 1
#define MAP_PRIVATE 2
#define MAP_FIXED 16
#if __NPK_DEFAULT || __NPK_POSIX(202405L)
#define MAP_ANONYMOUS 32
#define MAP_ANON MAP_ANONYMOUS
#endif
#define MAP_FAILED ((void *)-1)
#define MS_ASYNC 1
#define MS_INVALIDATE 2
#define MS_SYNC 4
#define MCL_CURRENT 1
#define MCL_FUTURE 2
#define POSIX_MADV_NORMAL 0
#define POSIX_MADV_RANDOM 1
#define POSIX_MADV_SEQUENTIAL 2
#define POSIX_MADV_WILLNEED 3
#define POSIX_MADV_DONTNEED 4
#if __NPK_DEFAULT
#define MADV_NORMAL 0
#define MADV_RANDOM 1
#define MADV_SEQUENTIAL 2
#define MADV_WILLNEED 3
#define MADV_DONTNEED 4
int madvise(void *, size_t, int);
#endif
#if __NPK_GNU
#define MREMAP_MAYMOVE 1
#define MREMAP_FIXED 2
#define MREMAP_DONTUNMAP 4
void *mremap(void *, size_t, size_t, int, ...);
#endif

int shm_open(const char *, int, mode_t);
int shm_unlink(const char *);
void *mmap(void *, size_t, int, int, int, off_t);
#if __NPK_LFS64
void *mmap64(void *, size_t, int, int, int, off64_t);
#endif
int mprotect(void *, size_t, int);
int munmap(void *, size_t);
int msync(void *, size_t, int);
int mlock(const void *, size_t);
int munlock(const void *, size_t);
int mlockall(int);
int munlockall(void);
int posix_madvise(void *, size_t, int);

__NPK_END
#endif
