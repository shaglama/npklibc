/* Keep the same inputs and binary result format across all libraries. */
#define _POSIX_C_SOURCE 200809L
#include <langinfo.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "timer.h"

static char a[8193], b[8193], key[8193];
static volatile unsigned long observed;
#define TIME(index,expr) do { \
    unsigned long sum=0, start=now(); \
    for (unsigned long i=0;i<reps;i++) { \
        __asm__ volatile ("" ::: "memory"); \
        sum+=(expr); \
    } \
    row[index]=now()-start; \
    observed=sum; \
    if (!sum) return index; \
} while (0)

int main(void) {
    locale_t c=newlocale(LC_ALL_MASK,"C",0),u=newlocale(LC_ALL_MASK,"C.UTF-8",0);
    if (!c || !u || !setlocale(LC_ALL,"C")) return 1;
    unsigned long reps=65536, row[8]={reps};
    char date[80];
    struct tm t={.tm_year=124,.tm_mon=1,.tm_mday=29,.tm_wday=4,.tm_hour=12};
    TIME(1,*setlocale(LC_CTYPE,NULL));
    TIME(2,*localeconv()->decimal_point);
    TIME(3,*nl_langinfo_l(i&1?DAY_1:MON_1,u));
    TIME(4,uselocale(i&1?c:u)!=0);
    TIME(5,MB_CUR_MAX);
    TIME(6,strftime_l(date,sizeof date,"%a %b %e %H:%M:%S %Y",&t,u));
    if (!uselocale(LC_GLOBAL_LOCALE)) return 2;
    unsigned long start=now();
    for (unsigned long i=0;i<reps;i++) {
        locale_t loc=duplocale(u);
        if (!loc) return 3;
        freelocale(loc);
    }
    row[7]=now()-start;
    if (write(1,row,sizeof row)!=sizeof row) return 4;
    const size_t sizes[]={16,256,2047,2048,2049,8192};
    for (size_t j=0;j<sizeof sizes/sizeof *sizes;j++) {
        size_t n=sizes[j];
        memset(a,'a',n);
        memset(b,'a',n);
        b[n-1]='b';
        a[n]=b[n]=0;
        row[0]=n;
        row[1]=reps=4194304/n;
        TIME(2,strcoll_l(a,b,u)<0);
        TIME(3,strxfrm_l(key,a,n+1,u));
        if (strcmp(key,a) || write(1,row,32)!=32) return 5;
    }
    freelocale(u);
    freelocale(c);
    return 0;
}
