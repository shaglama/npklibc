#ifndef NPKLIBC_PWD_H
#define NPKLIBC_PWD_H
#include <sys/types.h>
struct passwd {
    char *pw_name, *pw_passwd;
    uid_t pw_uid;
    gid_t pw_gid;
    char *pw_gecos, *pw_dir, *pw_shell;
};
struct passwd *getpwuid(uid_t);
struct passwd *getpwnam(const char *);
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || _POSIX_C_SOURCE >= 199506L || _XOPEN_SOURCE >= 500
int getpwuid_r(uid_t, struct passwd *restrict, char *restrict, size_t, struct passwd **restrict);
int getpwnam_r(const char *restrict, struct passwd *restrict, char *restrict, size_t,
               struct passwd **restrict);
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || _XOPEN_SOURCE >= 500
struct passwd *getpwent(void);
void setpwent(void);
void endpwent(void);
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE)
#include <bits/file.h>
struct passwd *fgetpwent(FILE *);
int putpwent(const struct passwd *, FILE *);
#endif
#ifdef _GNU_SOURCE
int getpwent_r(struct passwd *restrict, char *restrict, size_t, struct passwd **restrict);
int fgetpwent_r(FILE *restrict, struct passwd *restrict, char *restrict, size_t, struct passwd **restrict);
#endif
#endif
