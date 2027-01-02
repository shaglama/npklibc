/* Message catalogs built by the test itself. glibc has no usable locale
   here, so it only takes part in the untranslated cases. */
#define _GNU_SOURCE
#include <errno.h>
#include <langinfo.h>
#include <libintl.h>
#include <limits.h>
#include <locale.h>
#include <nl_types.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"catalogs line %d\n",__LINE__); _Exit(1); } } while (0)
#define EQ(x,y) (!strcmp((x),(y)))

static void untranslated(void)
{
    puts(textdomain(NULL));
    puts(bindtextdomain("pl","loc"));
    puts(bindtextdomain("pl",NULL));
    puts(textdomain("pl"));
    for (unsigned long n=0;n<3;n++) printf("%s %s\n",ngettext("file","files",n),dcngettext("none","a","b",n,LC_TIME));
    printf("%s %s\n",gettext("file"),dcgettext("none","text",LC_TIME));
    CHECK(textdomain("messages"));
    printf("%d\n",catopen("./missing.cat",NL_CAT_LOCALE)==(nl_catd)-1);
}

#ifndef __GLIBC__
struct entry { const char *id; size_t idlen; const char *text; size_t len; };
#define E(id,text) {id,sizeof id-1,text,sizeof text-1}
#define COUNT(x) (sizeof x/sizeof *x)

static void swap(void *p,size_t n)
{
    for (unsigned char *b=p;n>=4;n-=4,b+=4) {
        unsigned char x=b[0],y=b[1];
        b[0]=b[3]; b[1]=b[2]; b[2]=y; b[3]=x;
    }
}
static void store(const char *path,const void *data,size_t n)
{
    char dir[300];
    for (const char *s=path;(s=strchr(s,'/'));s++) {
        snprintf(dir,sizeof dir,"%.*s",(int)(s-path),path);
        CHECK(!mkdir(dir,0700) || errno==EEXIST);
    }
    FILE *f=fopen(path,"w");
    CHECK(f && fwrite(data,1,n,f)==n && !fclose(f));
}
/* Entries are given in strcmp order. */
static void mo(const char *path,const struct entry *e,size_t n,int big)
{
    union { uint32_t w[200]; char c[6000]; } u={{0x950412de,0,n,28,28+8*n,0,28+16*n}};
    size_t at=28+16*n;
    for (size_t pass=0;pass<2;pass++) for (size_t i=0;i<n;i++) {
        size_t len=pass?e[i].len:e[i].idlen;
        CHECK(at+len<sizeof u.c);
        u.w[7+2*(pass*n+i)]=len;
        u.w[8+2*(pass*n+i)]=at;
        memcpy(u.c+at,pass?e[i].text:e[i].id,len+1);
        at+=len+1;
    }
    if (big) swap(u.w,28+16*n);
    store(path,u.c,at);
}
#define MO(path,...) do { const struct entry e_[]={__VA_ARGS__}; mo(path,e_,COUNT(e_),0); } while (0)
#define HEAD "Content-Type: text/plain; charset=UTF-8\n"
#define POLISH "nplurals=3; plural=(n==1 ? 0 : n%10>=2 && n%10<=4 && (n%100<10 || n%100>=20) ? 1 : 2);\n"

static void translated(void)
{
    const struct entry pl[]={E("",HEAD "Plural-Forms: " POLISH),E("file\0files","plik\0pliki\0plik\303\263w"),
                             E("hello","cze\305\233\304\207"),E("menu\4Open","Otw\303\263rz")};
    mo("loc/pl/LC_MESSAGES/pl.mo",pl,COUNT(pl),0);
    mo("loc/pl/LC_MESSAGES/big.mo",pl,COUNT(pl),1);
    MO("loc/de/LC_MESSAGES/pl.mo",E("hello","hallo"));
    CHECK(setlocale(LC_CTYPE,"C.UTF-8"));
    /* The environment alone selects nothing. */
    CHECK(!setenv("LC_ALL","pl_PL.UTF-8",1) && EQ(dgettext("pl","hello"),"hello") && !unsetenv("LC_ALL"));
    CHECK(EQ(setlocale(LC_MESSAGES,"pl_PL.UTF-8"),"pl_PL.UTF-8"));
    CHECK(bindtextdomain("big","loc"));
    for (int big=0;big<2;big++) {
        const char *d=big?"big":"pl";
        const char *const form[]={"plik","pliki","plik\303\263w"};
        for (unsigned long n=0;n<130;n++) {
            int k=n==1?0:n%10>=2 && n%10<=4 && (n%100<10 || n%100>=20)?1:2;
            CHECK(EQ(dngettext(d,"file","files",n),form[k]));
        }
        /* The plural does not take part in the lookup. */
        CHECK(EQ(dngettext(d,"file","other",5),form[2]) && EQ(dgettext(d,"file"),"plik"));
        CHECK(EQ(dgettext(d,"menu\4Open"),"Otw\303\263rz") && EQ(dgettext(d,"Open"),"Open"));
        CHECK(EQ(dgettext(d,"hello"),"cze\305\233\304\207") && EQ(dngettext(d,"none","nones",1),"none"));
    }
    locale_t de=newlocale(LC_MESSAGES_MASK,"de_DE.UTF-8",(locale_t)0);
    CHECK(de && uselocale(de)==LC_GLOBAL_LOCALE && EQ(dgettext("pl","hello"),"hallo"));
    CHECK(EQ(setlocale(LC_MESSAGES,NULL),"pl_PL.UTF-8"));
    CHECK(uselocale(LC_GLOBAL_LOCALE)==de && !EQ(dgettext("pl","hello"),"hallo"));
    freelocale(de);
    CHECK(EQ(dcgettext("pl","hello",LC_TIME),"hello"));

    /* Strings stay valid however many catalogs follow. */
    const char *first=dgettext("pl","hello"),*many[40];
    for (int i=0;i<40;i++) {
        char path[64],domain[8],text[8];
        snprintf(domain,sizeof domain,"d%d",i);
        snprintf(path,sizeof path,"loc/pl/LC_MESSAGES/%s.mo",domain);
        snprintf(text,sizeof text,"text%d",i);
        const struct entry e={"hello",5,text,strlen(text)};
        mo(path,&e,1,0);
        CHECK(bindtextdomain(domain,"loc"));
        many[i]=dgettext(domain,"hello");
    }
    for (int i=0;i<40;i++) CHECK(!strncmp(many[i],"text",4) && atoi(many[i]+4)==i);
    CHECK(EQ(first,"cze\305\233\304\207") && dgettext("pl","hello")==first);
    CHECK(setlocale(LC_MESSAGES,"C") && EQ(dgettext("pl","hello"),"hello"));
}

static void *reader(void *arg)
{
    int which=*(int *)arg;
    locale_t loc=newlocale(LC_MESSAGES_MASK,which?"de":"pl",(locale_t)0);
    CHECK(loc && (loc=newlocale(LC_CTYPE_MASK,"C.UTF-8",loc)) && uselocale(loc));
    for (int i=0;i<3000;i++) {
        char domain[8];
        snprintf(domain,sizeof domain,"d%d",i%40);
        CHECK(EQ(dgettext("pl","hello"),which?"hallo":"cze\305\233\304\207"));
        CHECK(!strncmp(dgettext(domain,"hello"),which?"hello":"text",4));
    }
    uselocale(LC_GLOBAL_LOCALE);
    freelocale(loc);
    return NULL;
}
static void threads(void)
{
    pthread_t t[4];
    int which[4]={0,1,0,1};
    for (int i=0;i<4;i++) CHECK(!pthread_create(t+i,NULL,reader,which+i));
    for (int i=0;i<4;i++) CHECK(!pthread_join(t[i],NULL));
}

/* Big-endian sets of numbered messages. The last one ends the file. */
static void cat(const char *path,const char *last)
{
    union { uint32_t w[32]; char c[256]; } u={{0xff88ff89,2,0,24,60, 1,2,0, 3,1,2,
        1,4,0, 2,4,4, 7,0,8}};
    size_t n=strlen(last)+1;
    u.w[18]=n;
    memcpy(u.c+80,"one\0two",8);
    memcpy(u.c+88,last,n);
    u.w[2]=68+n;
    swap(u.w,80);
    store(path,u.c,88+n);
}
static void numbered(void)
{
    cat("here.cat","last");
    cat("msg/de/found.cat","de");
    cat("msg/de_DE.UTF-8.found","full");
    nl_catd c=catopen("./here.cat",0);
    CHECK(c!=(nl_catd)-1);
    CHECK(EQ(catgets(c,1,1,"-"),"one") && EQ(catgets(c,1,2,"-"),"two") && EQ(catgets(c,3,7,"-"),"last"));
    errno=0;
    CHECK(EQ(catgets(c,3,8,"-"),"-") && errno==ENOMSG);
    errno=0;
    CHECK(EQ(catgets(c,2,1,"-"),"-") && errno==ENOMSG && !catclose(c));
    CHECK(!setenv("NLSPATH","missing/%N:msg/%L.%N:msg/%l/%N.cat",1));
    CHECK(setlocale(LC_MESSAGES,"de_DE.UTF-8") && (c=catopen("found",NL_CAT_LOCALE))!=(nl_catd)-1);
    CHECK(EQ(catgets(c,3,7,"-"),"full") && !catclose(c));
    CHECK(setlocale(LC_MESSAGES,"de_AT") && (c=catopen("found",NL_CAT_LOCALE))!=(nl_catd)-1);
    CHECK(EQ(catgets(c,3,7,"-"),"de") && !catclose(c));
    errno=0;
    CHECK(setlocale(LC_MESSAGES,"C") && catopen("found",NL_CAT_LOCALE)==(nl_catd)-1 && errno==ENOENT);
    CHECK(!unsetenv("NLSPATH"));
}
#endif

#ifdef NPK
static void fallbacks(void)
{
    MO("loc/en_US.UTF-8/LC_TIME/time.mo",E("hello","time"));
    CHECK(bindtextdomain("time","loc") && setlocale(LC_TIME,"en_US.UTF-8") && EQ(dcgettext("time","hello",LC_TIME),"time"));
    CHECK(setlocale(LC_TIME,"C") && EQ(dcgettext("time","hello",LC_TIME),"hello"));
    CHECK(bindtextdomain("lng","loc///") && textdomain("lng"));
    MO("loc/fr/LC_MESSAGES/lng.mo",E("hello","bonjour"));
    MO("loc/pt_BR/LC_MESSAGES/lng.mo",E("hello","oi"),E("only","s\303\263"));
    MO("loc/pt/LC_MESSAGES/lng.mo",E("bye","adeus"),E("hello","ol\303\241"));
    MO("loc/sr@latin/LC_MESSAGES/lng.mo",E("hello","zdravo"));
    CHECK(!setenv("LANGUAGE","fr",1) && EQ(gettext("hello"),"hello"));
    CHECK(setlocale(LC_MESSAGES,"pt_BR.UTF-8"));
    CHECK(EQ(gettext("hello"),"bonjour") && EQ(gettext("only"),"s\303\263") && EQ(gettext("bye"),"adeus"));
    CHECK(!setenv("LANGUAGE","xx::../fr:.:sr_RS@latin:fr",1) && EQ(gettext("hello"),"zdravo"));
    CHECK(!setenv("LANGUAGE","",1) && EQ(gettext("hello"),"oi"));
    CHECK(!unsetenv("LANGUAGE") && EQ(gettext("hello"),"oi") && EQ(gettext("none"),"none"));
    /* A new binding changes the next lookup. */
    MO("alt/pt_BR/LC_MESSAGES/lng.mo",E("hello","alt"));
    CHECK(EQ(bindtextdomain("lng","alt"),"alt") && EQ(gettext("hello"),"alt"));

    locale_t fr=newlocale(LC_MESSAGES_MASK,"fr_FR",(locale_t)0),c=newlocale(LC_ALL_MASK,"C",(locale_t)0);
    CHECK(fr && c && bindtextdomain("lng","loc") && bindtextdomain("pl","loc"));
    CHECK(EQ(gettext_l("hello",fr),"bonjour") && EQ(gettext_l("hello",c),"hello"));
    CHECK(EQ(dgettext_l("lng","hello",fr),"bonjour") && EQ(dcgettext_l("lng","hello",LC_MESSAGES,fr),"bonjour"));
    CHECK(EQ(dcgettext_l("lng","hello",LC_TIME,fr),"hello"));
    locale_t pl=newlocale(LC_MESSAGES_MASK,"pl",newlocale(LC_CTYPE_MASK,"C.UTF-8",(locale_t)0));
    CHECK(pl && EQ(dngettext_l("pl","file","files",3,pl),"pliki"));
    CHECK(EQ(dcngettext_l("pl","file","files",5,LC_MESSAGES,pl),"plik\303\263w"));
    CHECK(EQ(textdomain("pl"),"pl") && EQ(ngettext_l("file","files",1,pl),"plik") && EQ(ngettext_l("file","files",0,c),"files"));
    CHECK(TEXTDOMAIN_MAX>=255-3 && EQ(textdomain(""),"messages"));
}

/* A catalog found through NLSPATH replaces all others. */
static void templates(void)
{
    CHECK(textdomain("lng") && bindtextdomain("lng","loc") && setlocale(LC_MESSAGES,"pt_BR.UTF-8"));
    MO("nls/pt_BR.UTF-8.lng",E("hello","full"));
    MO("nls/lng/pt-BR-UTF-8%.mo",E("hello","parts"));
    MO("lng",E("hello","here"));
    store("nls/lng.cat","not a messages object, as catopen may use",41);
    const char *const cases[][2]={
        {"none/%L/%N.mo","oi"},{"nls/%N.cat:nls/%L.%N","full"},{"nls/%N/%l-%t-%c%%.mo:nls/%L.%N","parts"},
        {"%N","here"},{":nls/%L.%N","here"},{"nls/%L.%N:","full"},{"none::nls/%L.%N","here"},{"none:","here"},{"","oi"}
    };
    for (size_t i=0;i<COUNT(cases);i++)
        CHECK(!setenv("NLSPATH",cases[i][0],1) && EQ(gettext("hello"),cases[i][1]));
    CHECK(!setenv("NLSPATH","nls/%L.%N",1) && !setenv("LANGUAGE","fr",1));
    CHECK(EQ(gettext("hello"),"full") && EQ(gettext("only"),"only") && EQ(dgettext("pl","hello"),"hello"));
    /* The category and a locale object select the name. C is never translated. */
    MO("nls/fr_FR.lng",E("hello","salut"));
    locale_t fr=newlocale(LC_MESSAGES_MASK,"fr_FR",(locale_t)0);
    CHECK(fr && EQ(gettext_l("hello",fr),"salut") && EQ(dcgettext("lng","hello",LC_TIME),"hello"));
    freelocale(fr);
    CHECK(!setenv("NLSPATH","nls/fr_FR.%N",1) && EQ(gettext("hello"),"salut"));
    CHECK(setlocale(LC_MESSAGES,"C") && EQ(gettext("hello"),"hello"));
    CHECK(!unsetenv("NLSPATH") && !unsetenv("LANGUAGE"));
    /* Binding a directory looks again for a file that was missing. */
    CHECK(setlocale(LC_MESSAGES,"pt_BR") && bindtextdomain("late","loc") && EQ(dgettext("late","hello"),"hello"));
    MO("loc/pt/LC_MESSAGES/late.mo",E("hello","atrasado"));
    CHECK(EQ(dgettext("late","hello"),"hello") && bindtextdomain("late","loc") && EQ(dgettext("late","hello"),"atrasado"));
}

static void codesets(void)
{
    MO("loc/de/LC_MESSAGES/l1.mo",E("","Content-Type: text/plain; charset=ISO-8859-1\nPlural-Forms: nplurals=2; plural=n>1;\n"),
       E("cafe\0cafes","caf\351\0caf\351s"));
    MO("loc/de/LC_MESSAGES/u8.mo",E("",HEAD),E("euro","\342\202\254"),E("plain","schlicht"));
    CHECK(setlocale(LC_MESSAGES,"de_DE") && bindtextdomain("l1","loc") && bindtextdomain("u8","loc"));
    const char *s=dgettext("l1","cafe");
    CHECK(EQ(s,"caf\303\251") && EQ(dngettext("l1","cafe","cafes",2),"caf\303\251s") && dgettext("l1","cafe")==s);
    CHECK(EQ(bind_textdomain_codeset("l1","ISO-8859-1"),"ISO-8859-1") && EQ(dgettext("l1","cafe"),"caf\351"));
    CHECK(EQ(s,"caf\303\251"));
    /* A string without an exact conversion counts as missing. */
    CHECK(bind_textdomain_codeset("u8","ISO-8859-1") && EQ(dgettext("u8","euro"),"euro") && EQ(dgettext("u8","plain"),"schlicht"));
    CHECK(bind_textdomain_codeset("u8","ISO-8859-15") && EQ(dgettext("u8","euro"),"\244"));
}

static void rules(void)
{
    const struct { const char *rule; unsigned long n; int form; } v[]={
        {"nplurals=3; plural=n%3;",5,2},{"nplurals=3; plural=n;",7,-1},{"nplurals=2; plural=n/0;",4,1},
        {"nplurals=2; plural=n!=1 && 1/(n-1);",2,1},{"nplurals=4; plural=!n*3;",0,3},
        {"nplurals=4; plural=n<5?n<3?0:1:n>=9==0?2:3;",4,1},{"nplurals=4; plural=n<5?n<3?0:1:n>=9==0?2:3;",9,3},
        {"nplurals=2; plural=(n",3,1},{"nplurals=2; plural=n n;",1,0},{"nplurals=0; plural=0;",3,1},
        {"nplurals=2; plural=n==18446744073709551615;",ULONG_MAX,1},{"nplurals=9",3,1},
    };
    for (size_t i=0;i<COUNT(v);i++) {
        char path[64],domain[8],head[200];
        snprintf(domain,sizeof domain,"r%zu",i);
        snprintf(path,sizeof path,"loc/de/LC_MESSAGES/%s.mo",domain);
        int n=snprintf(head,sizeof head,HEAD "Plural-Forms: %s\n",v[i].rule);
        const struct entry e[]={{"",0,head,n},E("one\0many","f0\0f1\0f2\0f3")};
        mo(path,e,2,0);
        CHECK(bindtextdomain(domain,"loc"));
        char want[]="f0";
        want[1]+=v[i].form;
        CHECK(EQ(dngettext(domain,"one","many",v[i].n),v[i].form<0?"many":want));
    }
    /* A rule nested too deeply is ignored. */
    char deep[3000]=HEAD "Plural-Forms: nplurals=2; plural=";
    memset(deep+strlen(deep),'(',1000);
    const struct entry e[]={{"",0,deep,strlen(deep)},E("one\0many","f0\0f1")};
    mo("loc/de/LC_MESSAGES/deep.mo",e,2,0);
    CHECK(bindtextdomain("deep","loc") && EQ(dngettext("deep","one","many",2),"f1"));
}

static void damaged(void)
{
    char data[400];
    FILE *f=fopen("loc/pl/LC_MESSAGES/pl.mo","r");
    CHECK(f);
    size_t n=fread(data,1,sizeof data,f);
    CHECK(n>100 && n<sizeof data && !fclose(f));
    CHECK(setlocale(LC_MESSAGES,"de"));
    for (size_t k=0;k<n;k+=5) {
        char path[64],domain[8];
        snprintf(domain,sizeof domain,"c%zu",k);
        snprintf(path,sizeof path,"loc/de/LC_MESSAGES/%s.mo",domain);
        store(path,data,k);
        CHECK(bindtextdomain(domain,"loc"));
        const char *s=dgettext(domain,"hello");
        CHECK(EQ(s,"hello") || !strncmp(s,"cze",3));
    }
    /* The names of a path that cannot be a catalog are ignored too. */
    CHECK(!mkdir("loc/de/LC_MESSAGES/dir.mo",0700) && bindtextdomain("dir","loc") && EQ(dgettext("dir","hello"),"hello"));
    store("bad.cat","not a catalog",13);
    errno=0;
    CHECK(catopen("./bad.cat",0)==(nl_catd)-1 && errno==ENOENT);
    errno=0;
    CHECK(EQ(catgets((nl_catd)-1,1,1,"-"),"-") && errno==EBADF);
}
#endif

int main(void)
{
    unsetenv("LC_ALL");
    untranslated();
#ifndef __GLIBC__
    translated();
    threads();
    numbered();
#endif
#ifdef NPK
    fallbacks();
    templates();
    codesets();
    rules();
    damaged();
#endif
    return 0;
}
