#ifndef NPKLIBC_SYS_TYPES_H
#define NPKLIBC_SYS_TYPES_H
#include <bits/features.h>
#include <bits/size_t.h>
#include <bits/clock.h>
#include <bits/clockid.h>
#include <bits/pid.h>
#include <bits/suseconds.h>
#if __NPK_DEFAULT || (__NPK_XOPEN(500) && !__NPK_XOPEN(700))
#include <bits/useconds.h>
#endif
typedef long ssize_t;
typedef long off_t;
#if __NPK_LFS64
typedef long off64_t;
#endif
typedef long time_t, blkcnt_t, blksize_t;
typedef unsigned long dev_t, ino_t, nlink_t, fsblkcnt_t, fsfilcnt_t;
typedef unsigned int mode_t, uid_t, gid_t, id_t;
typedef int key_t;
#if __NPK_GNU || __NPK_POSIX(202405L)
#include <bits/reclen.h>
#endif
#if __NPK_GNU || __NPK_POSIX(199506L) || __NPK_XOPEN(500)
#include <bits/pthread.h>
#endif
#endif
