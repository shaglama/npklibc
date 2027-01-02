#ifndef NPKLIBC_GLOB_H
#define NPKLIBC_GLOB_H
#include <bits/features.h>
#include <bits/size_t.h>
__NPK_BEGIN
#if __NPK_DEFAULT
struct stat;
#endif
typedef struct {
    size_t gl_pathc;
    char **gl_pathv;
    size_t gl_offs;
#if __NPK_DEFAULT
    int gl_flags;
    int __capacity;
    void (*gl_closedir)(void *);
    void *(*gl_readdir)(void *);
    void *(*gl_opendir)(const char *);
    int (*gl_lstat)(const char *, struct stat *);
    int (*gl_stat)(const char *, struct stat *);
#else
    int __flags;
    int __capacity;
    void *__alt[5];
#endif
} glob_t;
#define GLOB_ERR 1
#define GLOB_MARK 2
#define GLOB_NOSORT 4
#define GLOB_DOOFFS 8
#define GLOB_NOCHECK 16
#define GLOB_APPEND 32
#define GLOB_NOESCAPE 64
#if __NPK_DEFAULT
#define GLOB_PERIOD 0x80
#define GLOB_MAGCHAR 0x100
#define GLOB_ALTDIRFUNC 0x200
#define GLOB_NOMAGIC 0x800
#define GLOB_TILDE 0x1000
#define GLOB_ONLYDIR 0x2000
#define GLOB_TILDE_CHECK 0x4000
#endif
#define GLOB_NOSPACE 1
#define GLOB_ABORTED 2
#define GLOB_NOMATCH 3
int glob(const char *__restrict, int, int (*)(const char *, int), glob_t *__restrict);
void globfree(glob_t *);
#if __NPK_LFS64
struct stat64;
typedef struct {
    size_t gl_pathc;
    char **gl_pathv;
    size_t gl_offs;
    int gl_flags;
    int __capacity;
    void (*gl_closedir)(void *);
    void *(*gl_readdir)(void *);
    void *(*gl_opendir)(const char *);
    int (*gl_lstat)(const char *, struct stat64 *);
    int (*gl_stat)(const char *, struct stat64 *);
} glob64_t;
int glob64(const char *__restrict, int, int (*)(const char *, int), glob64_t *__restrict);
void globfree64(glob64_t *);
#endif
__NPK_END
#endif
