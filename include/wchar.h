#ifndef NPKLIBC_WCHAR_H
#define NPKLIBC_WCHAR_H
#include <bits/features.h>
#include <bits/size_t.h>
#include <bits/wchar_t.h>
#include <bits/null.h>
#include <bits/mbstate.h>
#include <bits/wint.h>
#define WCHAR_MIN (-2147483647 - 1)
#define WCHAR_MAX 2147483647
#include <bits/file.h>
#if __NPK_C23
#define __STDC_VERSION_WCHAR_H__ 202311L
#endif
struct tm;

int fwprintf(FILE *restrict, const wchar_t *restrict, ...);
int wprintf(const wchar_t *restrict, ...);
int swprintf(wchar_t *restrict, size_t, const wchar_t *restrict, ...);
int vfwprintf(FILE *restrict, const wchar_t *restrict, __builtin_va_list);
int vwprintf(const wchar_t *restrict, __builtin_va_list);
int vswprintf(wchar_t *restrict, size_t, const wchar_t *restrict, __builtin_va_list);
#if __NPK_C23
#define fwscanf __npk_c23_fwscanf
#define wscanf __npk_c23_wscanf
#define swscanf __npk_c23_swscanf
#define vfwscanf __npk_c23_vfwscanf
#define vwscanf __npk_c23_vwscanf
#define vswscanf __npk_c23_vswscanf
#endif
int fwscanf(FILE *restrict, const wchar_t *restrict, ...);
int wscanf(const wchar_t *restrict, ...);
int swscanf(const wchar_t *restrict, const wchar_t *restrict, ...);
int vfwscanf(FILE *restrict, const wchar_t *restrict, __builtin_va_list);
int vwscanf(const wchar_t *restrict, __builtin_va_list);
int vswscanf(const wchar_t *restrict, const wchar_t *restrict, __builtin_va_list);

int fwide(FILE *, int);
wint_t fgetwc(FILE *);
wint_t getwc(FILE *);
wint_t getwchar(void);
wint_t ungetwc(wint_t, FILE *);
wchar_t *fgetws(wchar_t *restrict, int, FILE *restrict);
wint_t fputwc(wchar_t, FILE *);
wint_t putwc(wchar_t, FILE *);
wint_t putwchar(wchar_t);
int fputws(const wchar_t *restrict, FILE *restrict);

#if __NPK_C2X
#define wcstol __npk_binary_wcstol
#define wcstoul __npk_binary_wcstoul
#define wcstoll __npk_binary_wcstoll
#define wcstoull __npk_binary_wcstoull
#endif
long wcstol(const wchar_t *restrict, wchar_t **restrict, int);
unsigned long wcstoul(const wchar_t *restrict, wchar_t **restrict, int);
long long wcstoll(const wchar_t *restrict, wchar_t **restrict, int);
unsigned long long wcstoull(const wchar_t *restrict, wchar_t **restrict, int);
float wcstof(const wchar_t *restrict, wchar_t **restrict);
double wcstod(const wchar_t *restrict, wchar_t **restrict);
long double wcstold(const wchar_t *restrict, wchar_t **restrict);
size_t wcsftime(wchar_t *restrict, size_t, const wchar_t *restrict, const struct tm *restrict);

wint_t btowc(int);
int wctob(wint_t);
int mbsinit(const mbstate_t *);
size_t mbrlen(const char *restrict, size_t, mbstate_t *restrict);
size_t mbrtowc(wchar_t *restrict, const char *restrict, size_t, mbstate_t *restrict);
size_t wcrtomb(char *restrict, wchar_t, mbstate_t *restrict);
size_t mbsrtowcs(wchar_t *restrict, const char **restrict, size_t, mbstate_t *restrict);
size_t wcsrtombs(char *restrict, const wchar_t **restrict, size_t, mbstate_t *restrict);

size_t wcslen(const wchar_t *);
wchar_t *wcscpy(wchar_t *restrict, const wchar_t *restrict);
wchar_t *wcsncpy(wchar_t *restrict, const wchar_t *restrict, size_t);
wchar_t *wcscat(wchar_t *restrict, const wchar_t *restrict);
wchar_t *wcsncat(wchar_t *restrict, const wchar_t *restrict, size_t);
int wcscmp(const wchar_t *, const wchar_t *);
int wcsncmp(const wchar_t *, const wchar_t *, size_t);
int wcscoll(const wchar_t *, const wchar_t *);
size_t wcsxfrm(wchar_t *restrict, const wchar_t *restrict, size_t);
wchar_t *wcschr(const wchar_t *, wchar_t);
wchar_t *wcsrchr(const wchar_t *, wchar_t);
wchar_t *wcspbrk(const wchar_t *, const wchar_t *);
size_t wcsspn(const wchar_t *, const wchar_t *);
size_t wcscspn(const wchar_t *, const wchar_t *);
wchar_t *wcsstr(const wchar_t *, const wchar_t *);
wchar_t *wcstok(wchar_t *restrict, const wchar_t *restrict, wchar_t **restrict);

wchar_t *wmemchr(const wchar_t *, wchar_t, size_t);
int wmemcmp(const wchar_t *, const wchar_t *, size_t);
wchar_t *wmemcpy(wchar_t *restrict, const wchar_t *restrict, size_t);
wchar_t *wmemmove(wchar_t *, const wchar_t *, size_t);
wchar_t *wmemset(wchar_t *, wchar_t, size_t);
#if __NPK_C23
#define wcschr(s, c) \
    _Generic((1 ? (s) : (void *)(int *)0), \
        const void *: (const wchar_t *)(wcschr)((s), (c)), \
        default: (wcschr)((s), (c)))
#define wcsrchr(s, c) \
    _Generic((1 ? (s) : (void *)(int *)0), \
        const void *: (const wchar_t *)(wcsrchr)((s), (c)), \
        default: (wcsrchr)((s), (c)))
#define wcspbrk(s1, s2) \
    _Generic((1 ? (s1) : (void *)(int *)0), \
        const void *: (const wchar_t *)(wcspbrk)((s1), (s2)), \
        default: (wcspbrk)((s1), (s2)))
#define wcsstr(s1, s2) \
    _Generic((1 ? (s1) : (void *)(int *)0), \
        const void *: (const wchar_t *)(wcsstr)((s1), (s2)), \
        default: (wcsstr)((s1), (s2)))
#define wmemchr(s, c, n) \
    _Generic((1 ? (s) : (void *)(int *)0), \
        const void *: (const wchar_t *)(wmemchr)((s), (c), (n)), \
        default: (wmemchr)((s), (c), (n)))
#endif

#if __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(500)
#include <bits/va_list.h>
#endif
#if __NPK_GNU || __NPK_POSIX(200809L) || __NPK_XOPEN(700)
#include <bits/locale.h>
size_t wcsftime_l(wchar_t *restrict, size_t, const wchar_t *restrict, const struct tm *restrict, locale_t);
FILE *open_wmemstream(wchar_t **, size_t *);
size_t mbsnrtowcs(wchar_t *restrict, const char **restrict, size_t, size_t, mbstate_t *restrict);
size_t wcsnrtombs(char *restrict, const wchar_t **restrict, size_t, size_t, mbstate_t *restrict);
wchar_t *wcpcpy(wchar_t *restrict, const wchar_t *restrict);
wchar_t *wcpncpy(wchar_t *restrict, const wchar_t *restrict, size_t);
size_t wcsnlen(const wchar_t *, size_t);
wchar_t *wcsdup(const wchar_t *);
int wcscasecmp(const wchar_t *, const wchar_t *);
int wcsncasecmp(const wchar_t *, const wchar_t *, size_t);
int wcscasecmp_l(const wchar_t *, const wchar_t *, locale_t);
int wcsncasecmp_l(const wchar_t *, const wchar_t *, size_t, locale_t);
int wcscoll_l(const wchar_t *, const wchar_t *, locale_t);
size_t wcsxfrm_l(wchar_t *restrict, const wchar_t *restrict, size_t, locale_t);
#endif
#if __NPK_DEFAULT || __NPK_POSIX(202405L)
size_t wcslcpy(wchar_t *restrict, const wchar_t *restrict, size_t);
size_t wcslcat(wchar_t *restrict, const wchar_t *restrict, size_t);
#endif
#if __NPK_GNU || __NPK_HAS_XOPEN
int wcwidth(wchar_t);
int wcswidth(const wchar_t *, size_t);
#endif
#if __NPK_GNU
long wcstol_l(const wchar_t *restrict, wchar_t **restrict, int, locale_t);
unsigned long wcstoul_l(const wchar_t *restrict, wchar_t **restrict, int, locale_t);
long long wcstoll_l(const wchar_t *restrict, wchar_t **restrict, int, locale_t);
unsigned long long wcstoull_l(const wchar_t *restrict, wchar_t **restrict, int, locale_t);
float wcstof_l(const wchar_t *restrict, wchar_t **restrict, locale_t);
double wcstod_l(const wchar_t *restrict, wchar_t **restrict, locale_t);
long double wcstold_l(const wchar_t *restrict, wchar_t **restrict, locale_t);
wchar_t *wmempcpy(wchar_t *restrict, const wchar_t *restrict, size_t);
wchar_t *wcschrnul(const wchar_t *, wchar_t);
wchar_t *wcswcs(const wchar_t *, const wchar_t *);
#endif
#endif
