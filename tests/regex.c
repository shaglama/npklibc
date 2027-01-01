#define _GNU_SOURCE
#include <regex.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"regex line %d\n",__LINE__); _Exit(1); } } while (0)

static void examine(const char *pattern,int flags,const char *text,int opts)
{
    regex_t re;
    regmatch_t v[6];
    CHECK(!regcomp(&re,pattern,flags));
    int rc=regexec(&re,text,6,v,opts);
    CHECK(rc==0 || rc==REG_NOMATCH);
    printf("%zu %d",re.re_nsub,rc==0);
    if (!rc) for (size_t i=0;i<6;i++) printf(" %ld,%ld",(long)v[i].rm_so,(long)v[i].rm_eo);
    puts("");
    regfree(&re);
}

/* Exhaust the short binary strings, comparing overall spans even when
   more than one arrangement of subexpressions has the same length. */
static void corpus(void)
{
    const char *patterns[]={"^a|bb","(a|aa)*b","(a?)*","a(b|a){1,3}b","(a|b)*ab","^a*$",
                            "(ab|b)+$","(a|ba)?b+","a{0,2}ba?","(a|b)(a|b)","a*a","b*a*b*"};
    for (size_t i=0;i<sizeof patterns/sizeof *patterns;i++) {
        regex_t r;
        CHECK(!regcomp(&r,patterns[i],REG_EXTENDED));
        for (unsigned k=1;k<128;k++) {
            char s[8];
            size_t n=0;
            for (unsigned m=k;m>1;m>>=1) s[n++]=(m&1)?'b':'a';
            s[n]=0;
            regmatch_t span;
            int rc=regexec(&r,s,1,&span,0);
            CHECK(!rc || rc==REG_NOMATCH);
            putchar(rc?'-':'0'+span.rm_so);
            putchar(rc?'-':'0'+span.rm_eo);
        }
        puts("");
        regfree(&r);
    }
}

static void errors(void)
{
    const struct { const char *p; int error; } bad[]={
        {"[ab",REG_EBRACK},{"[b-a]",REG_ERANGE},{"[[:nothing:]]",REG_ECTYPE},
        {"a{3,1}",REG_BADBR},{"\\",REG_EESCAPE},{"(",REG_EPAREN},{"*a",REG_BADRPT}
    };
    for (size_t i=0;i<sizeof bad/sizeof *bad;i++) {
        regex_t re;
        int r=regcomp(&re,bad[i].p,REG_EXTENDED);
        CHECK(r!=0);
#ifdef NPK
        CHECK(r==bad[i].error);
#endif
        char text[8];
        size_t n=regerror(r,&re,NULL,0);
        memset(text,'!',8);
        CHECK(n>3 && regerror(r,&re,text,3)==n && text[0] && !text[2] && text[3]=='!');
    }
}

int main(void)
{
    static const char *patterns[]={
        "", "a", "^a", "a$", "^$", "a|aa", "([a-b]+)(c?)", "(a|bb)c", "a{0,3}b", "a{2,}",
        "((ab)+)b?", "(a(b(c)))", "[[:digit:]]{2,3}", "[^a-z]+", "a.*b", "a.+c", "[a-c]?[b-d]*",
        "(ab|ac)+", "(a|b)+c", "(ab){2,3}", "a{0}b", "[]-]", "[[:alpha:]]+[[:space:]]+[[:digit:]]+"
    };
    static const char *texts[]={"","a","ab","aab","aaabc","abbc","xababab","baacabc","1234","zyx 94","]-","\nb"};
    for (size_t i=0;i<sizeof patterns/sizeof *patterns;i++) {
        for (size_t j=0;j<sizeof texts/sizeof *texts;j++) examine(patterns[i],REG_EXTENDED,texts[j],0);
    }
    examine("^foo$",REG_EXTENDED|REG_ICASE|REG_NEWLINE,"X\nFOO\nz",REG_NOTBOL|REG_NOTEOL);
    examine("^abc",REG_EXTENDED,"abc",REG_NOTBOL);
    examine("ab$",REG_EXTENDED,"ab",REG_NOTEOL);
    examine("a[^z]*b",REG_EXTENDED|REG_NEWLINE,"a\nb",0);
    examine("a.b",REG_EXTENDED|REG_NEWLINE,"a\nb",0);
    examine("a\\+b",REG_EXTENDED,"a+b",0);
    examine("^\\(ab\\)\\{2,3\\}$",0,"ababab",0);
    examine("\\([a-z][a-z]*\\) \\1",0,"ABC abc abc",0);
    examine("a+b",0,"aa+a+b",0);
    corpus();
    errors();
    regex_t r;
    CHECK(!regcomp(&r,"^([a-z]+)$",REG_EXTENDED|REG_NOSUB));
    CHECK(!regexec(&r,"sample",0,NULL,0) && regexec(&r,"42",0,NULL,0)==REG_NOMATCH);
    regfree(&r);
    CHECK(setlocale(LC_CTYPE,"C.UTF-8"));
    examine("(é+).",REG_EXTENDED,"aéé😀",0);
#ifdef NPK
    regmatch_t m[2]={{2,6},{0,0}};
    CHECK(!regcomp(&r,"b+",REG_EXTENDED));
    CHECK(!regexec(&r,"bb\0bbb",1,m,REG_STARTEND) && m[0].rm_so==3 && m[0].rm_eo==6);
    regfree(&r);
    CHECK(regcomp(&r,"\\1",0)==REG_ESUBREG);
    CHECK(regcomp(&r,"(a{2000}){2000}",REG_EXTENDED)==REG_ESPACE);
    char *hay=malloc(32769);
    CHECK(hay);
    memset(hay,'a',32768);
    hay[32768]=0;
    CHECK(!regcomp(&r,"(a|aa)*z",REG_EXTENDED));
    CHECK(regexec(&r,hay,2,m,0)==REG_NOMATCH);
    hay[32767]='z';
    CHECK(!regexec(&r,hay,2,m,0) && m[0].rm_so==0 && m[0].rm_eo==32768);
    regfree(&r);
    free(hay);
#endif
    return 0;
}
