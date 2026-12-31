/* C and UTF-8 data shared with the static references. */
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <langinfo.h>
#include <limits.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#define CHECK(e) do { if (!(e)) { fprintf(stderr,"locale line %d: %s\n",__LINE__,#e); return 1; } } while (0)
#define EQ(x,y) (strcmp((x),(y))==0)
static int utf8(void) { return EQ(nl_langinfo(CODESET),"UTF-8"); }

static int conventions(void) {
    struct lconv *p=localeconv();
    CHECK(p && EQ(p->decimal_point,"."));
    CHECK(!*p->thousands_sep && !*p->grouping && !*p->int_curr_symbol && !*p->currency_symbol);
    CHECK(!*p->mon_decimal_point && !*p->mon_thousands_sep && !*p->mon_grouping);
    CHECK(!*p->positive_sign && !*p->negative_sign);
    CHECK(p->int_frac_digits==CHAR_MAX && p->frac_digits==CHAR_MAX);
    CHECK(p->p_cs_precedes==CHAR_MAX && p->n_cs_precedes==CHAR_MAX);
    CHECK(p->p_sep_by_space==CHAR_MAX && p->n_sep_by_space==CHAR_MAX);
    CHECK(p->p_sign_posn==CHAR_MAX && p->n_sign_posn==CHAR_MAX);
    CHECK(p->int_p_cs_precedes==CHAR_MAX && p->int_n_cs_precedes==CHAR_MAX);
    CHECK(p->int_p_sep_by_space==CHAR_MAX && p->int_n_sep_by_space==CHAR_MAX);
    CHECK(p->int_p_sign_posn==CHAR_MAX && p->int_n_sign_posn==CHAR_MAX);
    CHECK(EQ(nl_langinfo(RADIXCHAR),".") && EQ(nl_langinfo(THOUSEP),""));
    CHECK(EQ(nl_langinfo(YESEXPR),"^[yY]") && EQ(nl_langinfo(NOEXPR),"^[nN]"));
    char buf[16], *end;
    CHECK(snprintf(buf,sizeof buf,"%.2f",1.25)==4 && EQ(buf,"1.25"));
    CHECK(strtod("1.25,7",&end)==1.25 && EQ(end,",7"));
    return 0;
}

static int time_data(locale_t loc) {
    struct tm t={.tm_year=124,.tm_mon=1,.tm_mday=29,.tm_wday=4,.tm_hour=23,.tm_min=7,.tm_sec=5};
    char s[128], other[128];
    const nl_item fields[]={D_T_FMT,D_FMT,T_FMT,T_FMT_AMPM};
    const char *const directives[]={"%c","%x","%X","%r"};
    for (int i=0;i<4;i++) {
        const char *fmt=nl_langinfo_l(fields[i],loc);
        CHECK(*fmt && strftime_l(s,sizeof s,fmt,&t,loc));
        CHECK(strftime(other,sizeof other,directives[i],&t) && EQ(s,other));
        CHECK(puts(s)>=0);
    }
    CHECK(!strftime_l(s,10,"%x %X",&t,loc));
    for (int i=0;i<12;i++) {
        t.tm_mon=i;
        t.tm_wday=i%7;
        t.tm_hour=2*i;
        CHECK(strftime_l(s,sizeof s,"%A %a %B %b %p",&t,loc));
        CHECK(snprintf(other,sizeof other,"%s %s %s %s %s",
            nl_langinfo_l(DAY_1+i%7,loc),nl_langinfo_l(ABDAY_1+i%7,loc),
            nl_langinfo_l(MON_1+i,loc),nl_langinfo_l(ABMON_1+i,loc),
            nl_langinfo_l(i<6?AM_STR:PM_STR,loc))>0);
        CHECK(EQ(s,other) && puts(s)>=0);
    }
    return 0;
}

static int bytes(locale_t loc) {
#define BIT(f) (!!f(c)==!!f##_l(c,loc))
    for (int c=EOF;c<=UCHAR_MAX;c++) {
        CHECK(BIT(isalnum) && BIT(isalpha) && BIT(isblank) && BIT(iscntrl));
        CHECK(BIT(isdigit) && BIT(isgraph) && BIT(islower) && BIT(isprint));
        CHECK(BIT(ispunct) && BIT(isspace) && BIT(isupper) && BIT(isxdigit));
        CHECK(tolower(c)==tolower_l(c,loc) && toupper(c)==toupper_l(c,loc));
        CHECK(!!isalpha_l(c,loc)==((c>='A' && c<='Z') || (c>='a' && c<='z')));
    }
#undef BIT
    CHECK(!strcasecmp_l("HeLLo","hello",loc) && !strncasecmp_l("ABC","abz",2,loc));
    CHECK(strcasecmp_l("a","B",loc)<0 && strncasecmp_l("abz","ABC",3,loc)>0);
    char msg[128];
    CHECK(strlen(strerror_l(ENOENT,loc))<sizeof msg);
    strcpy(msg,strerror_l(ENOENT,loc));
    CHECK(*msg && EQ(msg,strerror(ENOENT)));
    return 0;
}

static int sign(int n) { return (n>0)-(n<0); }
static int order(locale_t loc) {
    const char *const words[]={""," ","!","0","A","Z","a","aa","ab","z","z",
        "e\xcc\x81","\xc3\x89","\xc3\xa9","\xce\xa9","\xe2\x82\xac",
        "\xe4\xb8\xad","\xf0\x9f\x8c\x8d"};
    enum { N=sizeof words/sizeof *words };
    char keys[N][32], buf[32];
    for (int i=0;i<N;i++) {
        const char *s=words[i];
        size_t n=strlen(s);
        CHECK(strxfrm(NULL,s,0)==n && strxfrm_l(NULL,s,0,loc)==n);
        CHECK(strxfrm_l(keys[i],s,sizeof keys[i],loc)==n && EQ(keys[i],s));
        for (size_t cap=0;cap<=n+2;cap++) {
            memset(buf,0x55,sizeof buf);
            CHECK(strxfrm(buf+1,s,cap)==n && buf[0]==0x55 && buf[cap+1]==0x55);
            if (cap>n) CHECK(EQ(buf+1,s));
            memset(buf,0x55,sizeof buf);
            CHECK(strxfrm_l(buf+1,s,cap,loc)==n && buf[0]==0x55 && buf[cap+1]==0x55);
            if (cap>n) CHECK(EQ(buf+1,s));
        }
    }
    for (int i=0;i<N;i++) for (int j=0;j<N;j++) {
        int cmp=sign(strcoll_l(words[i],words[j],loc));
        CHECK(cmp==sign(strcoll(words[i],words[j])) && cmp==sign(strcmp(keys[i],keys[j])));
        CHECK(putchar('0'+cmp+1)!=EOF);
    }
    CHECK(putchar('\n')!=EOF);
    static char s[8194],dst[8196];
    const int sizes[]={2047,2048,2049,8193};
    for (int i=0;i<4;i++) {
        size_t n=sizes[i];
        memset(s,'q',n);
        s[n]=0;
        dst[n+1]='!';
        CHECK(strxfrm_l(dst,s,n+1,loc)==n && dst[n+1]=='!' && EQ(dst,s));
        CHECK(!strcoll(dst,s));
        dst[n-1]='r';
        CHECK(strcoll_l(dst,s,loc)>0);
    }
    return 0;
}

int main(void) {
    CHECK(EQ(setlocale(LC_ALL,NULL),"C") && MB_CUR_MAX==1 && !utf8());
    CHECK(!conventions() && EQ(setlocale(LC_ALL,"POSIX"),"C"));
    CHECK(uselocale((locale_t)0)==LC_GLOBAL_LOCALE);
    locale_t c=newlocale(LC_ALL_MASK,"C",0),u=newlocale(LC_ALL_MASK,"C.UTF-8",0);
    CHECK(c && u);
    for (int i=0;i<2;i++) {
        locale_t loc=i?u:c;
        CHECK(setlocale(LC_ALL,i?"C.UTF-8":"C") && utf8()==i);
        CHECK((MB_CUR_MAX>1)==i && MB_CUR_MAX<=MB_LEN_MAX);
        CHECK(!conventions() && !time_data(loc) && !bytes(loc) && !order(loc));
    }
    CHECK(uselocale(c)==LC_GLOBAL_LOCALE && !utf8() && MB_CUR_MAX==1);
    CHECK(setlocale(LC_ALL,"C") && uselocale(u)==c);
    CHECK(utf8() && MB_CUR_MAX>1 && EQ(setlocale(LC_CTYPE,NULL),"C"));
    CHECK(uselocale(0)==u);
    locale_t copy=duplocale(u);
    CHECK(copy && uselocale(copy)==u);
    freelocale(u);
    CHECK(utf8());
    CHECK(uselocale(LC_GLOBAL_LOCALE)==copy && !utf8());
    freelocale(copy);
    freelocale(c);
    CHECK(setlocale(LC_CTYPE,"C.UTF-8") && utf8());
    char saved[1024];
    CHECK(strlen(setlocale(LC_ALL,0))<sizeof saved);
    strcpy(saved,setlocale(LC_ALL,0));
    CHECK(setlocale(LC_ALL,"C") && !utf8());
    CHECK(setlocale(LC_ALL,saved) && utf8());
    CHECK(!fflush(stdout));
    return 0;
}
