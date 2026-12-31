#ifndef NPKLIBC_UNISTD_H
#define NPKLIBC_UNISTD_H
#include <sys/types.h>

#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
extern char **environ;
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE)
int getpagesize(void);
#endif
ssize_t read(int, void *, size_t);
ssize_t write(int, const void *, size_t);
int close(int);
_Noreturn void _exit(int);

#endif
