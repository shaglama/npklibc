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

static void long_text(const char *pattern,int flags,char *s,size_t n,long from,long to)
{
    regex_t r;
    regmatch_t m[3];
    CHECK(!regcomp(&r,pattern,flags));
    s[n]=0;
    CHECK(regexec(&r,s,3,m,0)==(from<0?REG_NOMATCH:0));
    if (from>=0) CHECK(m[0].rm_so==from && m[0].rm_eo==to);
    regfree(&r);
}
/* Back-reference searches whose states repeat, and misses in long text. */
static void searches(void)
{
    examine("\\(a*\\)*\\1b",0,"aaaaaaaaaaaa",0);
    examine("\\([a-z]*\\)*-\\1",0,"abcdefghijkl",0);
    examine("^\\(.*\\)\\1$",0,"abcabcabcabc",0);
    char *s=malloc(1500001);
    CHECK(s);
    for (int i=0;i<1500000;i++) s[i]="abc"[i%3];
    long_text("\\(.\\)\\1",0,s,1500000,-1,-1);
    long_text("needle",0,s,1500000,-1,-1);
    memcpy(s+1400000,"\nXNeeDle",8);
    long_text("^x(needle|nail)",REG_EXTENDED|REG_ICASE|REG_NEWLINE,s,1500000,1400001,1400008);
    memset(s,'x',1000);
    long_text("\\(.*\\)=\\1",0,s,1000,-1,-1);
    s[700]='=';
#if defined(__GLIBC__) || defined(NPK)
    long_text("\\(.*\\)=\\1",0,s,1000,401,1000);
#endif
    free(s);
}

#ifdef NPK
/* Each group takes the longest text that the rest of the match allows, or
   the shortest if it asks for that. An independent reading of the rule
   gave the spans. */
static void spans(const regex_t *re,const char *text,char *out)
{
    regmatch_t m[10];
    CHECK(!regexec(re,text,10,m,0) && re->re_nsub<10);
    for (size_t i=0;i<=re->re_nsub;i++)
        out+=sprintf(out,"%s%td,%td",i?" ":"",m[i].rm_so,m[i].rm_eo);
}
static void groups(void)
{
    const struct { const char *p; int flags; const char *s, *v; } cases[]={
        {"(a|ab)(c|bcd)(d*)",REG_EXTENDED,"abcd","0,4 0,2 2,3 3,4"},
        {"(a*)(ab)*(b*)",REG_EXTENDED,"abb","0,3 0,1 -1,-1 1,3"},
        {"(a*)(ab|b)*",REG_EXTENDED,"aab","0,3 0,2 2,3"},
        {"((a)|b)*",REG_EXTENDED,"ab","0,2 1,2 -1,-1"},
        {"(a|ab|c|bcd)*(d*)",REG_EXTENDED,"abcd","0,4 1,4 4,4"},
        {"(x|xy|y|yz)*",REG_EXTENDED,"xyz","0,3 1,3"},
        {"((a|ab)(bc|c)?)*",REG_EXTENDED,"ababcab","0,7 5,7 5,7 -1,-1"},
        {"(a?)((ab)?)(b?)",REG_EXTENDED,"ab","0,2 0,1 1,1 -1,-1 1,2"},
        {"(a*)*(x)",REG_EXTENDED,"x","0,1 0,0 0,1"},
        {"(a?|ab){2}",REG_EXTENDED,"aab","0,3 1,3"},
        {"(.*?).*",REG_EXTENDED,"abcdef","0,6 0,0"},
        {"(.*?b)(.*)",REG_EXTENDED,"aabab","0,5 0,3 3,5"},
        {"a+?",REG_EXTENDED,"aaa","0,1"},
        {"(a+?)(a*)",REG_EXTENDED,"aaa","0,3 0,1 1,3"},
        {"(a?\?)(a?)",REG_EXTENDED,"a","0,1 0,0 0,1"},
        {"(a{2,3}?)(a*)",REG_EXTENDED,"aaaaa","0,5 0,2 2,5"},
        {"(foo|.*?);",REG_EXTENDED,"xfoo;bar;","0,5 0,4"},
        {"(.*?)(c|$)",REG_EXTENDED,"abcabc","0,3 0,2 2,3"},
        {"((a|b)+?)(b*)",REG_EXTENDED,"abbb","0,4 0,1 0,1 1,4"},
        {"(a*)(.*)",REG_EXTENDED|REG_MINIMAL,"aab","0,0 0,0 0,0"},
        {"(a*?)(b*)",REG_EXTENDED|REG_MINIMAL,"aabb","0,2 0,2 2,2"},
        {"(a+)(a*?)",REG_EXTENDED|REG_MINIMAL,"aaa","0,3 0,1 1,3"},
        {".*b",REG_EXTENDED|REG_MINIMAL,"abab","0,2"},
        {"^(.*)$",REG_EXTENDED|REG_NEWLINE,"ab\ncd","0,2 0,2"},
        {"(.*?)b(.*)$",REG_EXTENDED|REG_NEWLINE,"ab\ncd","0,2 0,1 2,2"},
        {"((a)|b)*\\1",REG_EXTENDED,"abb","0,3 1,2 -1,-1"},
        {"(.)(.*?)\\1",REG_EXTENDED,"abcabca","0,4 0,1 1,3"},
        {"(é|éa)(a?)",REG_EXTENDED,"xéa","1,4 1,4 4,4"},
    };
    regex_t r;
    char out[512];
    for (size_t i=0;i<sizeof cases/sizeof *cases;i++) {
        CHECK(!regcomp(&r,cases[i].p,cases[i].flags));
        spans(&r,cases[i].s,out);
        if (strcmp(out,cases[i].v)) {
            fprintf(stderr,"%s on %s: %s instead of %s\n",cases[i].p,cases[i].s,out,cases[i].v);
            _Exit(1);
        }
        regfree(&r);
    }
    /* The groups of a long match are settled one block of offsets at a time. */
    const size_t n=400000;
    char *s=malloc(n+1);
    CHECK(s);
    for (size_t i=0;i<n;i++) s[i]="abcd"[i%4];
    s[n]=0;
    CHECK(!regcomp(&r,"^((a|ab)(c|bcd)(d*))*$",REG_EXTENDED));
    spans(&r,s,out);
    CHECK(!strcmp(out,"0,400000 399996,400000 399996,399998 399998,399999 399999,400000"));
    regfree(&r);
    CHECK(!regcomp(&r,"(.*)(ab|abcd)(.*?)(d+)",REG_EXTENDED));
    spans(&r,s,out);
    CHECK(!strcmp(out,"0,400000 0,399996 399996,399998 399998,399999 399999,400000"));
    regfree(&r);
    free(s);
    /* A basic expression has no shortest repetitions. */
    CHECK(!regcomp(&r,"\\(a*\\)",REG_MINIMAL));
    spans(&r,"aa",out);
    CHECK(!strcmp(out,"0,2 0,2"));
    regfree(&r);
    CHECK(!regcomp(&r,"a*?",0));
    spans(&r,"aa?",out);
    CHECK(!strcmp(out,"0,3"));
    regfree(&r);
    CHECK(regcomp(&r,"a**",REG_EXTENDED)==REG_BADRPT && regcomp(&r,"a*?\?",REG_EXTENDED)==REG_BADRPT);
}
#endif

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
    /* An optional repetition does not take an empty match. */
    examine("(a*){1,2}",REG_EXTENDED,"a",0);
    examine("(a*)*",REG_EXTENDED,"b",0);
    examine("\\(a*\\)*\\1",0,"aa",0);
    corpus();
    errors();
    searches();
    regex_t r;
    CHECK(!regcomp(&r,"^([a-z]+)$",REG_EXTENDED|REG_NOSUB));
    CHECK(!regexec(&r,"sample",0,NULL,0) && regexec(&r,"42",0,NULL,0)==REG_NOMATCH);
    regfree(&r);
    CHECK(setlocale(LC_CTYPE,"C.UTF-8"));
    examine("(é+).",REG_EXTENDED,"aéé😀",0);
    examine("[^a].$",REG_EXTENDED,"aaa😀é",0);
    examine("x|é",REG_EXTENDED,"abè😀éx",0);
#ifdef NPK
    groups();
    /* One of the other libraries fails each of these. */
    const struct { const char *p; int flags; const char *s; regoff_t v[4]; } cases[]={
        {"(a*){0,3}b",REG_EXTENDED,"aab",{0,3,0,2}}, {"((a|b)*c*){2,}$",REG_EXTENDED,"abcab",{0,5,3,5}},
        {"\\(.\\)\\(.\\).*\\2\\1$",0,"xabcdeba",{1,8,1,2}}, {"(()|a)+b",REG_EXTENDED,"aab",{0,3,1,2}},
        {"(([a-z]*)*)\\1(a|[b-c]?)x",REG_EXTENDED,"acx",{1,3,1,1}}, {"(a*)*\\1*b",REG_EXTENDED,"aaab",{0,4,0,3}}
    };
    for (size_t i=0;i<sizeof cases/sizeof *cases;i++) {
        regmatch_t v[2];
        CHECK(!regcomp(&r,cases[i].p,cases[i].flags) && !regexec(&r,cases[i].s,2,v,0));
        regoff_t got[]={v[0].rm_so,v[0].rm_eo,v[1].rm_so,v[1].rm_eo};
        if (memcmp(got,cases[i].v,sizeof got)) {
            fprintf(stderr,"%s: %d,%d %d,%d\n",cases[i].p,(int)got[0],(int)got[1],(int)got[2],(int)got[3]);
            _Exit(1);
        }
        regfree(&r);
    }
    regmatch_t m[2]={{2,6},{0,0}};
    CHECK(!regcomp(&r,"b+",REG_EXTENDED));
    CHECK(!regexec(&r,"bb\0bbb",1,m,REG_STARTEND) && m[0].rm_so==3 && m[0].rm_eo==6);
    regfree(&r);
    CHECK(regcomp(&r,"\\1",0)==REG_ESUBREG);
    const struct { const char *p; int error; } bad[]={{"a\\{1a\\}",REG_BADBR},{"a\\{1",REG_EBRACE},{"a\\{",REG_EBRACE},
        {"a\\{1}",REG_EBRACE},{"a**",REG_BADRPT},{"a\\{2,1\\}",REG_BADBR}};
    for (size_t i=0;i<sizeof bad/sizeof *bad;i++) CHECK(regcomp(&r,bad[i].p,0)==bad[i].error);
    CHECK(regcomp(&r,"a{1",REG_EXTENDED)==REG_EBRACE && regcomp(&r,"a{1a}",REG_EXTENDED)==REG_BADBR);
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
