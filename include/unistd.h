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
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || _POSIX_C_SOURCE >= 200809L || _XOPEN_SOURCE >= 500
ssize_t pread(int, void *, size_t, off_t);
ssize_t pwrite(int, const void *, size_t, off_t);
#endif
#if defined(_GNU_SOURCE) || defined(_LARGEFILE64_SOURCE)
ssize_t pread64(int, void *, size_t, off64_t);
ssize_t pwrite64(int, const void *, size_t, off64_t);
#endif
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
int chdir(const char *);
int fchdir(int);
char *getcwd(char *, size_t);
int link(const char *, const char *);
int linkat(int, const char *, int, const char *, int);
int symlinkat(const char *, int, const char *);
ssize_t readlink(const char *restrict, char *restrict, size_t);
ssize_t readlinkat(int, const char *restrict, char *restrict, size_t);
int chown(const char *, uid_t, gid_t);
int lchown(const char *, uid_t, gid_t);
int fchown(int, uid_t, gid_t);
int fchownat(int, const char *, uid_t, gid_t, int);
int faccessat(int, const char *, int, int);
int fsync(int);
int fdatasync(int);
extern char *optarg;
extern int optind, opterr, optopt;
int getopt(int, char *const [], const char *);
unsigned sleep(unsigned);
unsigned alarm(unsigned);
pid_t getpid(void);
pid_t getppid(void);
pid_t fork(void);
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || (defined(_XOPEN_SOURCE) && _XOPEN_SOURCE >= 500)
pid_t vfork(void);
#endif
int execve(const char *, char *const [], char *const []);
int pause(void);
int execv(const char *, char *const []);
int execvp(const char *, char *const []);
int execl(const char *, const char *, ...);
int execlp(const char *, const char *, ...);
int execle(const char *, const char *, ...);
#ifdef _GNU_SOURCE
int execvpe(const char *, char *const [], char *const []);
#endif
uid_t getuid(void);
uid_t geteuid(void);
gid_t getgid(void);
gid_t getegid(void);
int getgroups(int, gid_t []);
int setuid(uid_t);
int setgid(gid_t);
int seteuid(uid_t);
int setegid(gid_t);
pid_t getpgrp(void);
pid_t getpgid(pid_t);
int setpgid(pid_t, pid_t);
pid_t getsid(pid_t);
pid_t setsid(void);
pid_t tcgetpgrp(int);
int tcsetpgrp(int, pid_t);
int gethostname(char *, size_t);
char *ttyname(int);
int ttyname_r(int, char *, size_t);
char *getlogin(void);
int getlogin_r(char *, size_t);
void sync(void);
int nice(int);
#define F_ULOCK 0
#define F_LOCK 1
#define F_TLOCK 2
#define F_TEST 3
int lockf(int, int, off_t);
int isatty(int);
long pathconf(const char *, int);
long fpathconf(int, int);
size_t confstr(int, char *, size_t);
long sysconf(int);
#define _CS_PATH 0
#define _PC_LINK_MAX 0
#define _PC_MAX_CANON 1
#define _PC_MAX_INPUT 2
#define _PC_NAME_MAX 3
#define _PC_PATH_MAX 4
#define _PC_PIPE_BUF 5
#define _PC_CHOWN_RESTRICTED 6
#define _PC_NO_TRUNC 7
#define _PC_VDISABLE 8
#define _PC_SYNC_IO 9
#define _PC_ASYNC_IO 10
#define _PC_PRIO_IO 11
#define _PC_FILESIZEBITS 13
#define _PC_SYMLINK_MAX 19
#define _PC_2_SYMLINKS 20
#define _SC_ARG_MAX 0
#define _SC_CHILD_MAX 1
#define _SC_CLK_TCK 2
#define _SC_NGROUPS_MAX 3
#define _SC_OPEN_MAX 4
#define _SC_STREAM_MAX 5
#define _SC_PRIORITY_SCHEDULING 10
#define _SC_ASYNCHRONOUS_IO 12
#define _SC_PRIORITIZED_IO 13
#define _SC_FSYNC 15
#define _SC_MESSAGE_PASSING 20
#define _SC_SEMAPHORES 21
#define _SC_SHARED_MEMORY_OBJECTS 22
#define _SC_AIO_LISTIO_MAX 23
#define _SC_AIO_MAX 24
#define _SC_AIO_PRIO_DELTA_MAX 25
#define _SC_MQ_OPEN_MAX 27
#define _SC_MQ_PRIO_MAX 28
#define _SC_VERSION 29
#define _SC_PAGESIZE 30
#define _SC_PAGE_SIZE _SC_PAGESIZE
#define _SC_SEM_VALUE_MAX 33
#define _SC_IOV_MAX 60
#define _SC_UIO_MAXIOV _SC_IOV_MAX
#define _SC_GETGR_R_SIZE_MAX 69
#define _SC_GETPW_R_SIZE_MAX 70
#define _SC_THREAD_DESTRUCTOR_ITERATIONS 73
#define _SC_THREAD_KEYS_MAX 74
#define _SC_THREAD_STACK_MIN 75
#define _SC_THREAD_THREADS_MAX 76
#define _SC_NPROCESSORS_ONLN 84
#define _SC_PHYS_PAGES 85
#define _SC_AVPHYS_PAGES 86
#endif
