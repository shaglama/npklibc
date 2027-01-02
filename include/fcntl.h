#ifndef NPKLIBC_FCNTL_H
#define NPKLIBC_FCNTL_H
#include <sys/types.h>
#include <bits/seek.h>

#include <bits/open_flags.h>
#include <bits/features.h>
__NPK_BEGIN
#define O_ACCMODE (03 | O_SEARCH)
#define O_DIRECTORY 0200000
#define O_NOFOLLOW 0400000
#define O_TTY_INIT 0
/* Linux has one descriptor kind for both; it is not open for reading. */
#define O_SEARCH 010000000
#define O_EXEC 010000000
#if __NPK_DEFAULT
#define O_ASYNC 020000
#endif
#if __NPK_GNU
#define O_PATH 010000000
#define O_TMPFILE (020000000 | O_DIRECTORY)
#define O_DIRECT 040000
#define O_LARGEFILE 0
#define O_NOATIME 01000000
#define F_SETSIG 10
#define F_GETSIG 11
#define F_SETLEASE 1024
#define F_GETLEASE 1025
#define F_NOTIFY 1026
#define F_ADD_SEALS 1033
#define F_GET_SEALS 1034
#define F_SEAL_SEAL 1
#define F_SEAL_SHRINK 2
#define F_SEAL_GROW 4
#define F_SEAL_WRITE 8
#define F_OWNER_TID 0
#define F_GETPIPE_SZ 1032
#define F_SETPIPE_SZ 1031
#endif

#define AT_FDCWD (-100)
#define AT_SYMLINK_NOFOLLOW 0x100
#define AT_REMOVEDIR 0x200
#define F_DUPFD 0
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4
#define F_GETLK 5
#define F_SETLK 6
#define F_SETLKW 7
#define F_SETOWN 8
#define F_GETOWN 9
#if __NPK_GNU || __NPK_POSIX(202405L)
#define F_SETOWN_EX 15
#define F_GETOWN_EX 16
#define F_OWNER_PID 1
#define F_OWNER_PGRP 2
struct f_owner_ex { int type; pid_t pid; };
#endif
#if __NPK_GNU || __NPK_POSIX(202405L) || __NPK_XOPEN(800)
#define F_OFD_GETLK 36
#define F_OFD_SETLK 37
#define F_OFD_SETLKW 38
#endif
#define F_DUPFD_CLOEXEC 1030
#define FD_CLOEXEC 1
#define F_RDLCK 0
#define F_WRLCK 1
#define F_UNLCK 2
struct flock {
    short l_type, l_whence;
    off_t l_start, l_len;
    pid_t l_pid;
};

int open(const char *, int, ...);
int openat(int, const char *, int, ...);
int creat(const char *, mode_t);
int fcntl(int, int, ...);
#define POSIX_FADV_NORMAL 0
#define POSIX_FADV_RANDOM 1
#define POSIX_FADV_SEQUENTIAL 2
#define POSIX_FADV_WILLNEED 3
#define POSIX_FADV_DONTNEED 4
#define POSIX_FADV_NOREUSE 5
int posix_fadvise(int, off_t, off_t, int);
int posix_fallocate(int, off_t, off_t);
#if __NPK_LFS64
int open64(const char *, int, ...);
int openat64(int, const char *, int, ...);
int creat64(const char *, mode_t);
int posix_fadvise64(int, off64_t, off64_t, int);
int posix_fallocate64(int, off64_t, off64_t);
#endif
#define AT_SYMLINK_FOLLOW 0x400
#define AT_EACCESS 0x200
#if __NPK_GNU
#define AT_EMPTY_PATH 0x1000
#endif
__NPK_END
#endif
