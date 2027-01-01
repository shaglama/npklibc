/* Stream fixed ASCII runs and reuse one compiled expression. Include
   buffer accounting and capture extraction in every timed operation. */
#include <iconv.h>
#include <regex.h>
#include <string.h>
#include <unistd.h>
#define NPK_BENCH_CLOCK_ID 3L
#include "timer.h"

int main(void)
{
    unsigned long times[4]={0};
    char text[2049], wide[4098];
    memset(text,'X',sizeof text);
    iconv_t cd=iconv_open("UTF-16LE","UTF-8");
    if (cd==(iconv_t)-1) return 2;
    for (size_t n=2047;n<=2049;n++) {
        unsigned long start=now();
        for (int j=0;j<1000;j++) {
            char *src=text, *dst=wide;
            size_t left=n, space=2*n;
            if (iconv(cd,&src,&left,&dst,&space) || left || space || src!=text+n || dst!=wide+2*n) return 3;
        }
        times[n-2047]=now()-start;
        for (size_t i=0;i<n;i++) if (wide[2*i]!='X' || wide[2*i+1]) return 4;
    }
    if (iconv_close(cd)) return 5;
    regex_t re;
    if (regcomp(&re,"^([[:alpha:]]+)-([0-9]+)$",REG_EXTENDED)) return 6;
    regmatch_t m[3];
    unsigned long start=now();
    for (int j=0;j<20000;j++) {
        if (regexec(&re,"sample-2048",3,m,0) || m[0].rm_so || m[0].rm_eo!=11 ||
            m[1].rm_so || m[1].rm_eo!=6 || m[2].rm_so!=7 || m[2].rm_eo!=11) return 7;
    }
    times[3]=now()-start;
    regfree(&re);
    return write(1,times,sizeof times)!=sizeof times;
}
