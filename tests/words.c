#define _GNU_SOURCE
#include <wordexp.h>
#include <stdio.h>
#include <stdlib.h>
#include <locale.h>
#include <string.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"words line %d\n",__LINE__); _Exit(1); } } while (0)

static void show(wordexp_t *p, size_t off)
{
    CHECK(p->we_wordv && !p->we_wordv[off+p->we_wordc]);
    printf("%zu",p->we_wordc);
    for (size_t i=0;i<off;i++) CHECK(!p->we_wordv[i]);
    for (size_t i=0;i<p->we_wordc;i++) printf(" <%s>",p->we_wordv[off+i]);
    puts("");
}
#ifdef NPK
const char __npk_passwd_path[32]="passwd";

static void reject(void)
{
    wordexp_t w={0};
    CHECK(!wordexp("kept",&w,0));
    for (int i=0;i<=WRDE_NOCMD;i+=WRDE_NOCMD) {
        CHECK(wordexp("bad $(touch marker)",&w,WRDE_APPEND|i)==WRDE_CMDSUB);
        CHECK(wordexp("\"\x60touch marker\x60\"",&w,WRDE_REUSE|i)==WRDE_CMDSUB);
        CHECK(wordexp("${MISSING:-$(touch marker)}",&w,WRDE_APPEND|i)==WRDE_CMDSUB);
        CHECK(w.we_wordc==1 && !strcmp(w.we_wordv[0],"kept") && !w.we_wordv[1]);
        CHECK(access("marker",F_OK)==-1);
    }
    wordfree(&w);
    CHECK(wordexp("ok $MISSING",&w,WRDE_UNDEF)==WRDE_BADVAL && !w.we_wordv);
    CHECK(wordexp("x|more",&w,0)==WRDE_BADCHAR && !w.we_wordv);
    CHECK(wordexp("x\ny",&w,0)==WRDE_BADCHAR);
    CHECK(wordexp("x\\",&w,0)==WRDE_SYNTAX);
    CHECK(wordexp("x 'y",&w,0)==WRDE_SYNTAX);
    CHECK(wordexp("${BAD",&w,0)==WRDE_SYNTAX);
    CHECK(!wordexp("~ana/bin ~nobody /~ana",&w,0) && w.we_wordc==3);
    CHECK(!strcmp(w.we_wordv[0],"/a/bin") && !strcmp(w.we_wordv[1],"~nobody") && !strcmp(w.we_wordv[2],"/~ana"));
    wordfree(&w);
    CHECK(wordexp("$((1/0))",&w,0)==WRDE_SYNTAX);
    CHECK(wordexp("$((bad+1))",&w,WRDE_UNDEF)==WRDE_BADVAL);
    CHECK(wordexp("$((0x))",&w,0)==WRDE_SYNTAX);
    CHECK(wordexp("$((1+$(touch marker)))",&w,0)==WRDE_CMDSUB && access("marker",F_OK)==-1);
    CHECK(!setenv("N","-17",1) && !wordexp("$((N/$N-1)) $((0xf + 03)) $((-7%2))",&w,WRDE_NOCMD));
    CHECK(w.we_wordc==3 && !strcmp(w.we_wordv[0],"0") && !strcmp(w.we_wordv[1],"18") && !strcmp(w.we_wordv[2],"-1"));
    wordfree(&w);
    CHECK(!setenv("W","é😀",1) && setlocale(LC_CTYPE,"C.UTF-8"));
    CHECK(!wordexp("${#W}",&w,WRDE_NOCMD) && w.we_wordc==1 && !strcmp(w.we_wordv[0],"2"));
    wordfree(&w);
    CHECK(!setenv("IFS"," ,",1) && !setenv("LIST"," ,ab,, cd ,e, ",1));
    CHECK(!wordexp("$LIST",&w,0) && w.we_wordc==5);
    CHECK(!*w.we_wordv[0] && !strcmp(w.we_wordv[1],"ab") && !*w.we_wordv[2]);
    CHECK(!strcmp(w.we_wordv[3],"cd") && !strcmp(w.we_wordv[4],"e"));
    wordfree(&w);
    CHECK(!setenv("IFS","",1));
    CHECK(!wordexp("$VALUE",&w,0) && w.we_wordc==1 && !strcmp(w.we_wordv[0],"one two"));
    wordfree(&w);
    w.we_offs=(size_t)-1;
    CHECK(wordexp("x",&w,WRDE_DOOFFS)==WRDE_NOSPACE && !w.we_wordv);
}
#endif

int main(void)
{
    wordexp_t w={0};
    int flags=WRDE_NOCMD|WRDE_DOOFFS;
    w.we_offs=2;
    CHECK(!wordexp("say 'a b' \"\" x\\ y x\"z\" '$(no)' \\*",&w,flags));
    show(&w,2);
    CHECK(!wordexp("~ ~/tmp \"$HOME\" $VALUE \"${VALUE}\" pre${VALUE}post",&w,WRDE_DOOFFS|WRDE_APPEND));
    show(&w,2);
    CHECK(!wordexp("f*.txt \"f*\".txt missing* f?.txt f[ab].txt",&w,WRDE_REUSE|WRDE_NOCMD));
    show(&w,0);
    wordfree(&w);
    CHECK(!wordexp("$MISSING \"$MISSING\" ${MISSING:-alt} ${VALUE:+yes} ${#VALUE} \\$VALUE",&w,0));
    show(&w,0);
    wordfree(&w);
    CHECK(!wordexp("x$((2+3*4)) $(((2+3)*4)) $((21/3-9))",&w,0));
    show(&w,0);
    wordfree(&w);
    char buf[4099];
    for (size_t i=2047;i<=2049;i++) {
        memset(buf,'a',i);
        buf[i]=0;
        CHECK(!wordexp(buf,&w,WRDE_NOCMD) && w.we_wordc==1 && !strcmp(buf,w.we_wordv[0]));
        wordfree(&w);
    }
#ifdef NPK
    reject();
#endif
    return 0;
}
