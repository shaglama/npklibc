#define _GNU_SOURCE
#include <errno.h>
#include <fenv.h>
#include <float.h>
#include <inttypes.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>
#include <wctype.h>
#define CHECK(e) do { if (!(e)) { fprintf(stderr,"wide_numbers line %d: %s\n",__LINE__,#e); return 1; } } while (0)

static int integers(void) {
    const wchar_t *s=L"　-0x1Fa!";  /* U+3000 */
    wchar_t *p;
    CHECK(wcstol(s,&p,0)==-506 && p==s+7);
    CHECK(wcstoul(L"-1",&p,10)==ULONG_MAX && !*p);
    CHECK(wcstoll(L"-9223372036854775808",NULL,10)==LLONG_MIN);
    CHECK(wcstoull(L"18446744073709551615",NULL,10)==ULLONG_MAX);
    CHECK(wcstoimax(L" -ZZ/", &p,36)==-1295 && *p=='/');
    CHECK(wcstoumax(L"017",NULL,0)==15);
    errno=0;
    CHECK(wcstol(L"92233720368547758088888x",&p,10)==LONG_MAX && *p=='x' && errno==ERANGE);
    errno=0;
    CHECK(wcstoull(L"18446744073709551616",&p,10)==ULLONG_MAX && !*p && errno==ERANGE);
    CHECK(wcstol(L"42ı3", &p,10)==42 && *p==0x131);
    s=L"  +!";
    CHECK(!wcstol(s,&p,10) && p==s);
    for (int base=2;base<=36;base++) {
        wchar_t data[36];
        for (int i=0;i<35;i++) data[i]=i<9 ? '1'+i : 'a'+i-9;
        data[35]=0;
        unsigned long x=wcstoul(data,&p,base);
        CHECK(p==data+base-1);
        printf("%d %lu\n",base,x);
    }
    return 0;
}

static int reals(void) {
    wchar_t *p;
    CHECK(wcstof(L" 1.25!",&p)==1.25f && *p=='!');
    CHECK(wcstod(L"　-0x1.8p+2中",&p)==-6 && *p==0x4e2d);
    CHECK(wcstold(L"0x1.0000000000000002p+0",&p)==1.0L+LDBL_EPSILON && !*p);
    CHECK(wcstod(L"45e-?",&p)==45 && *p=='e');
    CHECK(wcstod(L"1.2ı",&p)==1.2 && *p==0x131);
    CHECK(isnan(wcstold(L"nan",&p)) && !*p);
    CHECK(isinf(wcstod(L"-inf",&p)) && !*p);
    errno=0;
    CHECK(isinf(wcstof(L"1e10000!",&p)) && *p=='!' && errno==ERANGE);
    const wchar_t *none=L"  -.no";
    CHECK(wcstold(none,&p)==0.0L && p==none);
    static wchar_t long_input[13010];
    long_input[0]='1';
    long_input[1]='.';
    for (int i=2;i<13000;i++) long_input[i]='0';
    long_input[13000]='1';
    CHECK(wcstod(long_input,&p)==1 && p==long_input+13001);
    return 0;
}

static int calendar(void) {
    struct tm t={.tm_year=124,.tm_mon=1,.tm_mday=29,.tm_wday=4,.tm_hour=13,.tm_min=6,.tm_sec=9};
    wchar_t line[64];
    const wchar_t *expected=L"中 Thursday 2024-02-29 13:06:09 % 🌍";
    size_t len=wcslen(expected);
    CHECK(wcsftime(line,len+1,L"中 %A %F %T %% 🌍",&t)==len && !wcscmp(line,expected));
    CHECK(wcsftime(line,len,L"中 %A %F %T %% 🌍",&t)==0);
    CHECK(wcsftime(line,0,L"%Y",&t)==0);
    return 0;
}

#ifdef NPKLIBC
static int profiles(void) {
    wchar_t *p;
    locale_t c=newlocale(LC_ALL_MASK,"C",0), u=newlocale(LC_ALL_MASK,"C.UTF-8",0);
    const wchar_t *s=L"　42";
    CHECK(c && u && !wcstol_l(s,&p,10,c) && p==s && wcstoul_l(s,&p,10,u)==42);
    CHECK(wcstoll_l(s,NULL,10,u)==42 && wcstoull_l(s,NULL,10,u)==42);
    CHECK(wcstod_l(s,&p,c)==0 && p==s && wcstod_l(s,&p,u)==42);
    CHECK(wcstof_l(s,NULL,u)==42 && wcstold_l(s,NULL,u)==42);
    struct tm t={.tm_year=124};
    wchar_t buf[8];
    CHECK(wcsftime_l(buf,8,L"%EY",&t,u)==4 && !wcscmp(buf,L"2024"));
    freelocale(c);
    freelocale(u);
    wchar_t probe[]={0,'1',0};
    for (int i=1;i<0x110000;i++) {
        probe[0]=i;
        if (i>127) CHECK((wcstol(probe,NULL,10)==1)==!!iswspace(i));
    }
    CHECK(!fesetround(FE_UPWARD));
    CHECK(wcstod(L"1.00000000000000000001",NULL)==1.0+DBL_EPSILON);
    CHECK(!fesetround(FE_TONEAREST));
    return 0;
}
#endif
int main(void) {
    CHECK(setlocale(LC_ALL,"C.UTF-8"));
    CHECK(!integers() && !reals() && !calendar());
#ifdef NPKLIBC
    CHECK(!profiles());
#endif
    return 0;
}
