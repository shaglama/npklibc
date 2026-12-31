#include <stdlib.h>
#include <inttypes.h>
#include <errno.h>
#include <wchar.h>
int main(void)
{
    wchar_t *p;
    long w = wcstol(L"0B1011!", &p, 0);
    char *end;
    long x = strtol("0b1011!", &end, 0);
#if __STDC_VERSION__ > 201710L
    if (w != 11 || *p != '!' || wcstoull(L"0b11", NULL, 2)!=3) return 6;
    if (wcstoimax(L"-0b101",NULL,0)!=-5 || wcstoumax(L"0b",&p,2) || *p!='b') return 7;
    if (x != 11 || *end != '!') return 1;
    if (strtoul("0B111", NULL, 2) != 7 || strtoumax("0b", &end, 0) || *end != 'b') return 2;
    if (strtoimax("-0b10", NULL, 2) != -2 || strtoll("0b10", NULL, 10)) return 3;
#else
    if (w || *p!='B') return 8;
    if (x != 0 || *end != 'b') return 4;
#endif
    if (strtol("1", &end, 1) || errno != EINVAL) return 5;
    return 0;
}
