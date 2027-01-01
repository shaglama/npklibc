/* For each generated ERE, emit the overall span for every binary word
   through length five. The leading bit marks the length. */
#include <regex.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    char p[128];
    while (fgets(p,sizeof p,stdin)) {
        p[strcspn(p,"\n")]=0;
        regex_t r;
        if (regcomp(&r,p,REG_EXTENDED)) return 1;
        for (unsigned k=1;k<64;k++) {
            char s[6];
            size_t n=0;
            for (unsigned i=k;i>1;i>>=1) s[n++]=(i&1)?'b':'a';
            s[n]=0;
            regmatch_t v;
            int e=regexec(&r,s,1,&v,0);
            if (e==REG_NOMATCH) { putchar('-'); putchar('-'); }
            else if (e) return 2;
            else { putchar('0'+v.rm_so); putchar('0'+v.rm_eo); }
        }
        putchar('\n');
        regfree(&r);
    }
    return ferror(stdin) || fflush(stdout);
}
