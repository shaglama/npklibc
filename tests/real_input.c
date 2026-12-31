#include <stdlib.h>
#include <errno.h>
#include <fenv.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <wchar.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
static char line[50000];

int main(void) {
    char *end;
    const char *bad=" \t-.";
    CHECK(strtod(bad,&end)==0 && end==bad);
    CHECK(strtod("  -1.e+!",&end)==-1 && *end=='e');
    CHECK(strtof("0x.p1",&end)==0 && *end=='x');
    CHECK(strtold("0X1.2P-",&end)==1.125L && *end=='P');
    CHECK(strtod("0x.8p-1!",&end)==0.25 && *end=='!');
    CHECK(isinf(strtod(" -InFinity!",&end)) && *end=='!');
    CHECK(isinf(strtof("iNfie",&end)) && *end=='i');
    CHECK(isnan(strtold("nan(a_7)!",&end)) && *end=='!');
    CHECK(isnan(strtod("NAN(++",&end)) && *end=='(');
    CHECK(signbit(strtof("-0e-9999999",0)));
    CHECK(atof("-125e-2")==-1.25);
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    errno=0;
    CHECK(isinf(strtod("1e99999999",0)) && errno==ERANGE);
    CHECK(fetestexcept(FE_OVERFLOW));
    errno=0;
    CHECK(strtod("1e-99999999",0)==0 && errno==ERANGE);
    CHECK(fetestexcept(FE_UNDERFLOW));
    int rounds[]={FE_TONEAREST,FE_TOWARDZERO,FE_UPWARD,FE_DOWNWARD};
    while (fgets(line,sizeof line,stdin)) {
        CHECK(!fesetround(rounds[line[0]-'0']));
        union { float f; double d; long double l; } x;
        const char *s=line+2;
        size_t n;
        errno=0;
        if (line[1]=='f') { x.f=strtof(s,&end); n=4; }
        else if (line[1]=='d') { x.d=strtod(s,&end); n=8; }
        else { x.l=strtold(s,&end); n=10; }
        int range=errno==ERANGE;
        CHECK(*end=='!' && end[1]=='\n' && !end[2]);
#ifdef NPKLIBC_WCHAR_H
        static wchar_t wide[50000];
        wchar_t *stop;
        size_t k=0;
        do { wide[k]=(unsigned char)s[k]; } while (s[k++]);
        union { float f; double d; long double l; } y;
        errno=0;
        if (n==4) y.f=wcstof(wide,&stop);
        else if (n==8) y.d=wcstod(wide,&stop);
        else y.l=wcstold(wide,&stop);
        CHECK((errno==ERANGE)==range && stop-wide==end-s && !memcmp(&x,&y,n));
#endif
        CHECK(fwrite(&x,1,n,stdout)==n && putchar(range)==range);
    }
    return ferror(stdin) || fflush(stdout);
}
