#ifndef NPKLIBC_UNISTD_H
#define NPKLIBC_UNISTD_H
#include <stddef.h>

typedef long ssize_t;
#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
extern char **environ;
ssize_t read(int, void *, size_t);
ssize_t write(int, const void *, size_t);
int close(int);
_Noreturn void _exit(int);

#endif
