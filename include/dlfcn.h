#ifndef NPKLIBC_DLFCN_H
#define NPKLIBC_DLFCN_H
#include <bits/features.h>

#define RTLD_LAZY 1
#define RTLD_NOW 2
#define RTLD_LOCAL 0
#define RTLD_GLOBAL 256

#if __NPK_GNU || __NPK_POSIX(202405L)
#define RTLD_DEFAULT ((void *)0)
#define RTLD_NEXT ((void *)-1)
#endif
#if __NPK_GNU
#define RTLD_NOLOAD 4
#define RTLD_NODELETE 4096
#endif

#ifdef __cplusplus
extern "C" {
#endif
void *dlopen(const char *, int);
void *dlsym(void *, const char *);
int dlclose(void *);
char *dlerror(void);
#ifdef __cplusplus
}
#endif
#endif
