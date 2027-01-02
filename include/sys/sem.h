#ifndef NPKLIBC_SYS_SEM_H
#define NPKLIBC_SYS_SEM_H
#include <bits/features.h>
#include <sys/ipc.h>
__NPK_BEGIN
struct semid_ds {
    struct ipc_perm sem_perm;
    time_t sem_otime;
    unsigned long __unused1;
    time_t sem_ctime;
    unsigned long __unused2;
    unsigned long sem_nsems;
    unsigned long __unused3;
    unsigned long __unused4;
};
struct sembuf {
    unsigned short sem_num;
    short sem_op;
    short sem_flg;
};
#define SEM_UNDO 0x1000
#define GETPID 11
#define GETVAL 12
#define GETALL 13
#define GETNCNT 14
#define GETZCNT 15
#define SETVAL 16
#define SETALL 17
int semget(key_t, int, int);
int semop(int, struct sembuf *, size_t);
int semctl(int, int, int, ...);
#if __NPK_GNU
#include <bits/timespec.h>
int semtimedop(int, struct sembuf *, size_t, const struct timespec *);
#endif
__NPK_END
#endif
