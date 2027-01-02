#ifndef NPKLIBC_SYS_PARAM_H
#define NPKLIBC_SYS_PARAM_H
#include <limits.h>
#include <sys/types.h>
#include <signal.h>
#include <sys/resource.h>
#define MAXSYMLINKS 20
#define MAXHOSTNAMELEN 64
#define MAXNAMLEN 255
#define MAXPATHLEN 4096
#define NBBY 8
#define NGROUPS NGROUPS_MAX
#define CANBSIZ 255
#define NOFILE 256
#define NCARGS 131072
#define DEV_BSIZE 512
#define NOGROUP (-1)
#ifndef NAME_MAX
#define NAME_MAX 255
#endif
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
#ifndef PIPE_BUF
#define PIPE_BUF 4096
#endif
#undef MIN
#undef MAX
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#define setbit(a, i) ((a)[(i) / 8] |= (unsigned char)(1U << ((i) % 8)))
#define clrbit(a, i) ((a)[(i) / 8] &= (unsigned char)~(1U << ((i) % 8)))
#define isset(a, i) ((a)[(i) / 8] & (1U << ((i) % 8)))
#define isclr(a, i) (!isset((a), (i)))
#define howmany(x, y) (((x) + ((y) - 1)) / (y))
#define roundup(x, y) (howmany((x), (y)) * (y))
#define powerof2(x) (!(((x) - 1) & (x)))
#endif
