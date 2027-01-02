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
#define RTLD_DI_LMID 1
#define RTLD_DI_LINKMAP 2
#define RTLD_DI_ORIGIN 6
typedef struct {
    const char *dli_fname;
    void *dli_fbase;
    const char *dli_sname;
    void *dli_saddr;
} Dl_info;
struct link_map {
    unsigned long l_addr;
    char *l_name;
    void *l_ld;
    struct link_map *l_next;
    struct link_map *l_prev;
};
#endif

#ifdef __cplusplus
extern "C" {
#endif
void *dlopen(const char *, int);
void *dlsym(void *, const char *);
int dlclose(void *);
char *dlerror(void);
#if __NPK_GNU
int dladdr(const void *, Dl_info *);
int dlinfo(void *restrict, int, void *restrict);
#endif
#ifdef __cplusplus
}
#endif
#endif
