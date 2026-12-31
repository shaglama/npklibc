/* Select the environment locale by default, or override it by name. */
#define _POSIX_C_SOURCE 200809L
#include <langinfo.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

int main(int argc, char **argv) {
    if (argc>2) {
        fputs("usage: locale [name]\n",stderr);
        return 2;
    }
    if (!setlocale(LC_ALL,argc==2 ? argv[1] : "")) {
        fputs("unsupported locale\n",stderr);
        return 1;
    }
    struct tm leap={.tm_year=124,.tm_mon=1,.tm_mday=29,.tm_wday=4};
    char date[64];
    if (!strftime(date,sizeof date,"%A, %d %B %Y",&leap)) return 1;
    if (printf("LC_CTYPE=%s  encoding=%s  max bytes=%zu\n",
               setlocale(LC_CTYPE,NULL),nl_langinfo(CODESET),MB_CUR_MAX)<0) return 1;
    if (printf("LC_TIME=%s  %s\n",setlocale(LC_TIME,NULL),date)<0) return 1;
    return fflush(stdout)!=0;
}
