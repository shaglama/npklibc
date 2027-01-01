#ifndef NPKLIBC_SYS_TYPES_H
#define NPKLIBC_SYS_TYPES_H
#include <stddef.h>
#include <bits/clock.h>
typedef long ssize_t;
typedef long off_t;
#if defined(_GNU_SOURCE) || defined(_LARGEFILE64_SOURCE)
typedef long off64_t;
#endif
typedef long time_t, blkcnt_t, blksize_t;
typedef unsigned long dev_t, ino_t, nlink_t, fsblkcnt_t, fsfilcnt_t;
typedef unsigned int mode_t, uid_t, gid_t, id_t;
typedef int pid_t;
#if defined(_GNU_SOURCE) || _POSIX_C_SOURCE >= 199506L || _XOPEN_SOURCE >= 500
#include <bits/pthread.h>
#endif
#endif
