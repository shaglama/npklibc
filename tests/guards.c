/* Test-only Linux fixture. Protect pages on both sides of the data, independently
   of the public mprotect implementation. Each input can end on the last readable byte. */
#define _POSIX_C_SOURCE 200809L
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <locale.h>
#include <wchar.h>

static char pages[5 * 4096] __attribute__((aligned(4096)));

static int protect(char *p)
{
    long result;
    __asm__ volatile ("syscall" : "=a"(result) : "a"(10L), "D"(p), "S"(4096L), "d"(0L)
                      : "rcx", "r11", "memory");
    return result != 0;
}

int main(void)
{
    if (protect(pages) || protect(pages + 8192) || protect(pages + 16384))
        return 1;
    for (size_t size = 1; size <= 4096; ++size) {
        char *src = pages + 8192 - size, *dst = pages + 16384 - size;
        memset(src, 'a', size);
        if (memchr(src, 'b', size) || strnlen(src, size) != size)
            return 2;
        if (strncpy(dst, src, size) != dst || strncmp(src, dst, size))
            return 3;
        src[size - 1] = 0;
        if (strlen(src) != size - 1 || strchr(src, 'b') || strrchr(src, 'b'))
            return 4;
        if (strcpy(dst, src) != dst || strcmp(src, dst))
            return 5;
        if (memcpy(dst, src, size) != dst || memcmp(dst, src, size))
            return 6;
        if (memmove(dst, src, size) != dst || memmove(src, dst, size) != src)
            return 7;
        if (strxfrm(NULL, src, 0) != size - 1 || strxfrm(dst, src, size) != size - 1 ||
            strcoll(src, dst) || strxfrm(dst+1, src, size-1) != size - 1)
            return 11;
    }
    /* Every partial UTF-8 prefix and every short output ends at the
       protection boundary. Never read one more byte to guess the length. */
    if (!setlocale(LC_CTYPE,"C.UTF-8")) return 12;
    const char *face="\xf0\x9f\x8c\x8d";
    for (size_t n=0;n<=4;n++) {
        mbstate_t st={0};
        char *p=pages+8192-n;
        if (n) memcpy(p,face,n);
        wchar_t wc=-1;
        if (mbrtowc(&wc,p,n,&st)!=(n==4?4:(size_t)-2)) return 13;
        if (n<4 && mbrtowc(&wc,face+n,4-n,&st)!=4-n) return 14;
        if (wc!=0x1f30d || !mbsinit(&st)) return 15;
        const wchar_t *cursor=&wc;
        memset(p,'!',n);
        if (wcsnrtombs(p,&cursor,1,n,&st)!=(n==4?4:0)) return 16;
        if (n<4 && (cursor!=&wc || (n && *p!='!'))) return 17;
        if (n==4 && memcmp(p,face,n)) return 18;
    }
    /* Give the ASCII loops ample output room but put each possible
       terminator position at the very end of the readable page. */
    for (size_t n=0;n<=32;n++) {
        char *p=pages+8192-1-n, buf[40];
        wchar_t *s=(wchar_t *)(pages+16384-4*(n+1)), text[40];
        memset(p,'a',n);
        p[n]=0;
        wmemset(s,'a',n);
        s[n]=0;
        text[n+1]='!';
        buf[n+1]='!';
        if (mbstowcs(text,p,40)!=n || wmemcmp(text,s,n+1) || text[n+1]!='!') return 23;
        if (wcstombs(buf,s,40)!=n || memcmp(buf,p,n+1) || buf[n+1]!='!') return 24;
        if (n) {
            p[n-1]='b';
            s[n-1]='b';
            const char *a=p;
            const wchar_t *b=s;
            mbstate_t st={0};
            if (mbsnrtowcs(text,&a,n,40,&st)!=n || a!=p+n || text[n-1]!='b') return 25;
            if (wcsnrtombs(buf,&b,n,40,&st)!=n || b!=s+n || buf[n-1]!='b') return 26;
        }
    }
    for (size_t n=1;n<=1024;n++) {
        wchar_t *s=(wchar_t *)(pages+8192-4*n), *out=(wchar_t *)(pages+16384-4*n);
        wmemset(s,0x4e2d,n);
        if (wcsnlen(s,n)!=n || wmemchr(s,0,n) || wcpncpy(out,s,n)!=out+n) return 19;
        s[n-1]=0;
        if (wcslen(s)!=n-1 || wcschr(s,0)!=s+n-1 || wcpcpy(out,s)!=out+n-1) return 20;
        if (wcsxfrm(out,s,n)!=n-1 || wcscmp(s,out) || wcsstr(s,out)!=s) return 21;
    }
    /* A string field can finish exactly at the width or at an earlier
       terminator. Neither case permits reading the following page. */
    for (int i=1;i<=64;i++) {
        char fmt[16], text[65];
        char *s=pages+8192-i;
        memset(s,'a',i);
        int n=-1;
        if (snprintf(fmt,sizeof fmt,"%%%ds%%n",i)<0) return 35;
        if (sscanf(s,fmt,text,&n)!=1 || n!=i || memcmp(text,s,i) || text[i]) return 36;
        s[i-1]=0;
        if (i>1 && (sscanf(s,"%64s%n",text,&n)!=1 || n!=i-1 || strcmp(text,s))) return 37;
    }
    /* Precision and width may be the only bounds on these arrays.
       Place data, output and a format string next to the guard. */
    char *last=pages+8192-4;
    wchar_t *edge=(wchar_t *)(pages+16384);
    memcpy(last,face,4);
    edge[-1]=0x1f30d;
    if (snprintf(NULL,0,"%.4ls",edge-1)!=4) return 27;
    if (swprintf(edge-2,2,L"%.1s",last)!=1 || edge[-2]!=0x1f30d || edge[-1]) return 28;
    wchar_t result[3];
    if (sscanf(last,"%1lc",result)!=1 || result[0]!=0x1f30d) return 29;
    edge[-1]=0x4e2d;
    if (swscanf(edge-1,L"%1ls",result)!=1 || result[0]!=0x4e2d || result[1]) return 30;
    if (swprintf(result,2,L"%.1ls",edge-1)!=1 || result[0]!=0x4e2d || result[1]) return 31;
    if (swprintf(edge-2,2,L"%*d",2147483647,1)>=0 || edge[-1]) return 32;
    wcscpy(edge-4,L"%lc");
    if (swprintf(result,2,edge-4,(wint_t)0x4e2d)!=1 || result[0]!=0x4e2d) return 33;
    if (swscanf(L"é",edge-4,result)!=1 || result[0]!=0xe9) return 34;
    if (!setlocale(LC_CTYPE,"C")) return 22;
    /* Delimiters at every alignment and at the final readable byte.
       A second pass without the delimiter must stop at the same page. */
    char *line = NULL;
    size_t cap = 0;
    for (int sep = 0; sep <= 255; ++sep) {
        for (int offset = 0; offset < 8; ++offset) {
            size_t n = 65 + offset + (sep % 32);
            char *src = pages + 8192 - n;
            memset(src, sep ^ 1, n);
            size_t at = n - 1 - (sep % 32);
            src[at] = (char)sep;
            FILE *f = fmemopen(src, n, "r");
            if (!f || getdelim(&line, &cap, sep, f) != (ssize_t)(at + 1) ||
                memcmp(src, line, at + 1) || line[at + 1]) return 8;
            if (fclose(f)) return 10;
            src[at] = (char)(sep ^ 1);
            f = fmemopen(src, n, "r");
            if (!f || getdelim(&line, &cap, sep, f) != (ssize_t)n ||
                memcmp(src, line, n) || line[n] || !feof(f) || fclose(f)) return 9;
        }
    }
    free(line);
    return 0;
}
