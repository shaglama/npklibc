#ifndef NPKLIBC_DIRENT_H
#define NPKLIBC_DIRENT_H
#include <bits/features.h>
#include <sys/types.h>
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
DIR *opendir(const char *);
DIR *fdopendir(int);
struct dirent *readdir(DIR *);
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
#endif
