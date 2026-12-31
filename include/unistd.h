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

#include <bits/seek.h>
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4
off_t lseek(int, off_t, int);
int dup(int);
int dup2(int, int);
int pipe(int [2]);
#if defined(_GNU_SOURCE) || (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 202405L)
int pipe2(int [2], int);
int dup3(int, int, int);
#endif
int access(const char *, int);
int truncate(const char *, off_t);
int ftruncate(int, off_t);
int unlink(const char *);
int unlinkat(int, const char *, int);
int symlink(const char *, const char *);
int rmdir(const char *);
#endif
