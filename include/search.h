#ifndef NPKLIBC_SEARCH_H
#define NPKLIBC_SEARCH_H
#include <bits/features.h>
#include <bits/size_t.h>
__NPK_BEGIN
typedef struct entry {
    char *key;
    void *data;
} ENTRY;
typedef enum { FIND, ENTER } ACTION;
typedef enum { preorder, postorder, endorder, leaf } VISIT;
void insque(void *, void *);
void remque(void *);
void *lfind(const void *, const void *, size_t *, size_t, int (*)(const void *, const void *));
void *lsearch(const void *, void *, size_t *, size_t, int (*)(const void *, const void *));
int hcreate(size_t);
void hdestroy(void);
ENTRY *hsearch(ENTRY, ACTION);
void *tdelete(const void *__restrict, void **__restrict, int (*)(const void *, const void *));
void *tfind(const void *, void *const *, int (*)(const void *, const void *));
void *tsearch(const void *, void **, int (*)(const void *, const void *));
void twalk(const void *, void (*)(const void *, VISIT, int));
#if __NPK_GNU || __NPK_POSIX(202405L)
typedef void posix_tnode;
#endif
#if __NPK_GNU
void tdestroy(void *, void (*)(void *));
#endif
__NPK_END
#endif
