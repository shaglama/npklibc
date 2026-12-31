#include <pwd.h>
#include <utime.h>
#include <sys/time.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <memory.h>
#include <stddef.h>
#include <unistd.h>
_Static_assert(sizeof(struct winsize)==8 && offsetof(struct winsize,ws_xpixel)==4, "winsize");
_Static_assert(sizeof(struct utimbuf)==16 && offsetof(struct utimbuf,modtime)==8, "seconds");
_Static_assert(sizeof(&utime)==8 && sizeof(&utimes)==8 && sizeof(&ioctl)==8 && sizeof(&memcpy)==8, "Unix I/O");
_Static_assert(sizeof(&getpwuid)==8 && sizeof(&getpwnam)==8 && _SC_GETPW_R_SIZE_MAX==70, "passwd");
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || _POSIX_C_SOURCE >= 199506L || _XOPEN_SOURCE >= 500
_Static_assert(sizeof(&getpwuid_r)==8 && sizeof(&getpwnam_r)==8, "reentrant passwd");
#else
int getpwuid_r,getpwnam_r;
#endif
#ifdef _GNU_SOURCE
_Static_assert(MREMAP_MAYMOVE==1 && MREMAP_FIXED==2 && MREMAP_DONTUNMAP==4 && sizeof(&mremap)==8, "remap");
#else
int mremap;
#if defined(MREMAP_MAYMOVE) || defined(MREMAP_FIXED) || defined(MREMAP_DONTUNMAP)
#error GNU mapping flags leaked
#endif
#endif
