/* Package 807 runnable binary-compatibility layout probe (npklibc vs glibc vs musl). */
#define _GNU_SOURCE
#include <aio.h>
#include <dirent.h>
#include <fenv.h>
#include <glob.h>
#include <locale.h>
#include <mqueue.h>
#include <netdb.h>
#include <pthread.h>
#include <regex.h>
#include <semaphore.h>
#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <termios.h>
#include <time.h>
#include <wchar.h>
#include <wordexp.h>

#define EMIT(T) printf("%s %zu %zu\n", #T, sizeof(T), _Alignof(T))

int main(void) {
    EMIT(pthread_mutex_t);
    EMIT(pthread_mutexattr_t);
    EMIT(pthread_cond_t);
    EMIT(pthread_condattr_t);
    EMIT(pthread_rwlock_t);
    EMIT(pthread_barrier_t);
    EMIT(pthread_attr_t);
    EMIT(sem_t);
    EMIT(jmp_buf);
    EMIT(sigjmp_buf);
    EMIT(sigset_t);
    EMIT(struct sigaction);
    EMIT(struct stat);
    EMIT(struct statvfs);
    EMIT(struct dirent);
    EMIT(struct termios);
    EMIT(fpos_t);
    EMIT(mbstate_t);
    EMIT(fenv_t);
    EMIT(regex_t);
    EMIT(glob_t);
    EMIT(wordexp_t);
    EMIT(struct aiocb);
    EMIT(struct mq_attr);
    EMIT(struct addrinfo);
    EMIT(struct msghdr);
    EMIT(struct timespec);
    EMIT(struct tm);
    EMIT(struct lconv);
    EMIT(div_t);
    return 0;
}
