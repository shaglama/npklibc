#ifndef NPKLIBC_NL_TYPES_H
#define NPKLIBC_NL_TYPES_H
#include <bits/features.h>
__NPK_BEGIN
typedef void *nl_catd;
typedef int nl_item;
#define NL_SETD 1
#define NL_CAT_LOCALE 1
nl_catd catopen(const char *, int);
char *catgets(nl_catd, int, int, const char *);
int catclose(nl_catd);
__NPK_END
#endif
