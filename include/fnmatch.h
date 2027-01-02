#ifndef NPKLIBC_FNMATCH_H
#define NPKLIBC_FNMATCH_H
#define FNM_NOMATCH 1
#define FNM_PATHNAME 1
#define FNM_NOESCAPE 2
#define FNM_PERIOD 4
#define FNM_IGNORECASE 16
#define FNM_LEADING_DIR 8
#define FNM_CASEFOLD FNM_IGNORECASE
int fnmatch(const char *, const char *, int);
#endif
