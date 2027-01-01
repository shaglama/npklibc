#ifndef NPKLIBC_GRP_H
#define NPKLIBC_GRP_H
#include <sys/types.h>
struct group {
    char *gr_name, *gr_passwd;
    gid_t gr_gid;
    char **gr_mem;
};
struct group *getgrgid(gid_t);
struct group *getgrnam(const char *);
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || _POSIX_C_SOURCE >= 199506L || _XOPEN_SOURCE >= 500
int getgrgid_r(gid_t, struct group *restrict, char *restrict, size_t, struct group **restrict);
int getgrnam_r(const char *restrict, struct group *restrict, char *restrict, size_t,
               struct group **restrict);
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || defined(_BSD_SOURCE)
int getgrouplist(const char *, gid_t, gid_t *, int *);
int setgroups(size_t, const gid_t *);
int initgroups(const char *, gid_t);
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || _XOPEN_SOURCE >= 500
struct group *getgrent(void);
void setgrent(void);
void endgrent(void);
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE)
#include <bits/file.h>
struct group *fgetgrent(FILE *);
int putgrent(const struct group *, FILE *);
#endif
#ifdef _GNU_SOURCE
int getgrent_r(struct group *restrict, char *restrict, size_t, struct group **restrict);
int fgetgrent_r(FILE *restrict, struct group *restrict, char *restrict, size_t, struct group **restrict);
#endif
#endif
