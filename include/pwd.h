#ifndef NPKLIBC_PWD_H
#define NPKLIBC_PWD_H
#include <bits/features.h>
#include <sys/types.h>
__NPK_BEGIN
struct passwd {
    char *pw_name, *pw_passwd;
    uid_t pw_uid;
    gid_t pw_gid;
    char *pw_gecos, *pw_dir, *pw_shell;
};
struct passwd *getpwuid(uid_t);
struct passwd *getpwnam(const char *);
#if __NPK_DEFAULT || __NPK_POSIX(199506L) || __NPK_XOPEN(500)
int getpwuid_r(uid_t, struct passwd *__restrict, char *__restrict, size_t, struct passwd **__restrict);
int getpwnam_r(const char *__restrict, struct passwd *__restrict, char *__restrict, size_t,
               struct passwd **__restrict);
#endif
#if __NPK_DEFAULT || __NPK_XOPEN(500)
struct passwd *getpwent(void);
void setpwent(void);
void endpwent(void);
#endif
#if __NPK_DEFAULT
#include <bits/file.h>
struct passwd *fgetpwent(FILE *);
int putpwent(const struct passwd *, FILE *);
#endif
#if __NPK_DEFAULT
int getpwent_r(struct passwd *__restrict, char *__restrict, size_t, struct passwd **__restrict);
int fgetpwent_r(FILE *__restrict, struct passwd *__restrict, char *__restrict, size_t, struct passwd **__restrict);
#endif
__NPK_END
#endif
