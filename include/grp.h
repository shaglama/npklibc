#ifndef NPKLIBC_GRP_H
#define NPKLIBC_GRP_H
#include <bits/features.h>
#include <sys/types.h>
__NPK_BEGIN
struct group {
    char *gr_name, *gr_passwd;
    gid_t gr_gid;
    char **gr_mem;
};
struct group *getgrgid(gid_t);
struct group *getgrnam(const char *);
#if __NPK_DEFAULT || __NPK_POSIX(199506L) || __NPK_XOPEN(500)
int getgrgid_r(gid_t, struct group *__restrict, char *__restrict, size_t, struct group **__restrict);
int getgrnam_r(const char *__restrict, struct group *__restrict, char *__restrict, size_t,
               struct group **__restrict);
#endif
#if __NPK_DEFAULT
int getgrouplist(const char *, gid_t, gid_t *, int *);
int setgroups(size_t, const gid_t *);
int initgroups(const char *, gid_t);
#endif
#if __NPK_DEFAULT || __NPK_XOPEN(500)
struct group *getgrent(void);
void setgrent(void);
void endgrent(void);
#endif
#if __NPK_DEFAULT
#include <bits/file.h>
struct group *fgetgrent(FILE *);
int putgrent(const struct group *, FILE *);
#endif
#if __NPK_DEFAULT
int getgrent_r(struct group *__restrict, char *__restrict, size_t, struct group **__restrict);
int fgetgrent_r(FILE *__restrict, struct group *__restrict, char *__restrict, size_t, struct group **__restrict);
#endif
__NPK_END
#endif
