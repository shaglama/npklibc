/* The size column is the UTF-8 length, excluding NUL, for both directions. */
#define _XOPEN_SOURCE 700
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>
#include <wctype.h>
#include "timer.h"

static char input[8193], output[8193];
static wchar_t text[8193], check[8193];
static volatile size_t observed;
#define TIME(index,expression) do { \
    size_t sum=0, start=now(); \
    for (size_t i=0; i<count; i++) { \
        __asm__ volatile ("" ::: "memory"); \
        sum+=(expression); \
    } \
    row[index]=now()-start; \
    observed=sum; \
    if (!sum) return 2; \
} while (0)

int main(void) {
    if (!setlocale(LC_CTYPE,"C.UTF-8")) return 1;
    static const wchar_t points[]={'A',0xe9,0x4e2d,0x1f30d};
    static const char *const codes[]={"A","\xc3\xa9","\xe4\xb8\xad","\xf0\x9f\x8c\x8d"};
    static const size_t sizes[]={16,256,2047,2048,2049,8192};
    mbstate_t state={0};
    wchar_t wc;
    size_t count=262144, row[7]={0,count};
    TIME(2,mbrtowc(&wc,codes[i%4],4,&state));
    TIME(3,wcrtomb(output,points[i%4],&state));
    TIME(4,!!iswalpha(points[i%4]));
    TIME(5,towlower(points[i%4]));
    TIME(6,wcwidth(points[i%4]));
    if (write(1,row,sizeof row)!=sizeof row) return 3;
    for (size_t j=0; j<sizeof sizes/sizeof *sizes; j++) {
        size_t n=sizes[j];
        row[0]=n;
        row[1]=count=1048576/n;
        memset(input,'A',n);
        input[n]=0;
        for (int mix=0; mix<=1; mix++) {
            if (mix) {
                for (size_t k=0;k+10<=n;k+=10) {
                    memcpy(input+k,"A\xc3\xa9\xe4\xb8\xad\xf0\x9f\x8c\x8d",10);
                }
            }
            size_t len=mbstowcs(text,input,n+1);
            if (len!=(mix?(n/10)*4+n%10:n)) return 4;
            const char *p;
            const wchar_t *q;
            TIME(2+2*mix,(p=input,mbsrtowcs(check,&p,len+1,&state)));
            if (p || wmemcmp(text,check,len+1)) return 5;
            TIME(3+2*mix,(q=text,wcsrtombs(output,&q,n+1,&state)));
            if (q || memcmp(input,output,n+1)) return 6;
            if (!mix) TIME(6,wcslen(text));
        }
        if (write(1,row,sizeof row)!=sizeof row) return 7;
    }
    return 0;
}
