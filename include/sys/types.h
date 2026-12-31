#ifndef NPKLIBC_SYS_TYPES_H
#define NPKLIBC_SYS_TYPES_H
#include <stddef.h>
typedef long ssize_t;
typedef long off_t;
typedef long time_t, blkcnt_t, blksize_t;
typedef unsigned long dev_t, ino_t, nlink_t;
typedef unsigned int mode_t, uid_t, gid_t;
typedef int pid_t;
#endif
