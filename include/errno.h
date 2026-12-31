#ifndef NPKLIBC_ERRNO_H
#define NPKLIBC_ERRNO_H

int *__errno_location(void);
#define errno (*__errno_location())
#define EINTR 4
#define EIO 5
#define EBADF 9
#define EAGAIN 11
#define ENOMEM 12
#define EFAULT 14
#define EINVAL 22
#define ENOSPC 28
#define EPIPE 32
#define EDOM 33
#define ERANGE 34
#define EILSEQ 84

#endif
