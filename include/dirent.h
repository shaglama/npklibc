#ifndef NPKLIBC_DIRENT_H
#define NPKLIBC_DIRENT_H
#include <bits/features.h>
#include <sys/types.h>
__NPK_BEGIN
typedef struct __npk_dir DIR;
struct dirent {
    ino_t d_ino;
    off_t d_off;
    unsigned short d_reclen;
    unsigned char d_type;
    char d_name[256];
};
#define DT_UNKNOWN 0
#define DT_FIFO 1
#define DT_CHR 2
#define DT_DIR 4
#define DT_BLK 6
#define DT_REG 8
#define DT_LNK 10
#define DT_SOCK 12
/* Linux reports these as regular files, so the values never appear. */
#define DT_MQ 64
#define DT_SEM 65
#define DT_SHM 66
#define DT_TMO 67
#if __NPK_GNU || __NPK_POSIX(202405L)
#include <bits/reclen.h>
struct posix_dent {
    ino_t d_ino;
    off_t d_off;
    reclen_t d_reclen;
    unsigned char d_type;
    char d_name[];
};
ssize_t posix_getdents(int, void *, size_t, int);
#endif
DIR *opendir(const char *);
DIR *fdopendir(int);
struct dirent *readdir(DIR *);
int readdir_r(DIR *__restrict, struct dirent *__restrict, struct dirent **__restrict);
int closedir(DIR *);
int dirfd(DIR *);
void rewinddir(DIR *);
long telldir(DIR *);
void seekdir(DIR *, long);
int scandir(const char *, struct dirent ***, int (*)(const struct dirent *), int (*)(const struct dirent **, const struct dirent **));
int alphasort(const struct dirent **, const struct dirent **);
#if __NPK_GNU
int versionsort(const struct dirent **, const struct dirent **);
#endif
#if __NPK_LFS64
struct dirent64 {
    ino_t d_ino;
    off64_t d_off;
    unsigned short d_reclen;
    unsigned char d_type;
    char d_name[256];
};
struct dirent64 *readdir64(DIR *);
int scandir64(const char *, struct dirent64 ***, int (*)(const struct dirent64 *), int (*)(const struct dirent64 **, const struct dirent64 **));
int alphasort64(const struct dirent64 **, const struct dirent64 **);
#if __NPK_GNU
int versionsort64(const struct dirent64 **, const struct dirent64 **);
#endif
#endif
__NPK_END
#endif
