/* npklibc policy where implementations differ. */
#define _GNU_SOURCE
#include <errno.h>
#include <langinfo.h>
#include <limits.h>
#include <locale.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(e) do { if (!(e)) { fprintf(stderr,"locale state line %d: %s\n",__LINE__,#e); return 1; } } while (0)
#define EQ(x,y) (strcmp((x),(y))==0)
static const int category[]={LC_CTYPE,LC_NUMERIC,LC_TIME,LC_COLLATE,LC_MONETARY,LC_MESSAGES};
static const int mask[]={LC_CTYPE_MASK,LC_NUMERIC_MASK,LC_TIME_MASK,LC_COLLATE_MASK,LC_MONETARY_MASK,LC_MESSAGES_MASK};
static const char *const keys[]={"LC_CTYPE","LC_NUMERIC","LC_TIME","LC_COLLATE","LC_MONETARY","LC_MESSAGES"};

_Static_assert(LC_ALL_MASK==(LC_CTYPE_MASK|LC_NUMERIC_MASK|LC_TIME_MASK|LC_COLLATE_MASK|LC_MONETARY_MASK|LC_MESSAGES_MASK),"category mask");
_Static_assert(sizeof(locale_t)==8 && MB_LEN_MAX==4,"locale ABI");
_Static_assert(sizeof(struct lconv)==96 && offsetof(struct lconv,int_frac_digits)==80,"lconv layout");
_Static_assert(offsetof(struct lconv,int_n_sign_posn)==93,"lconv tail");
_Static_assert(_Generic(MB_CUR_MAX,size_t:1,default:0),"MB_CUR_MAX type");

static const char *name(int utf) { return utf?"C.UTF-8":"C"; }
static const char *codeset(int utf) { return utf?"UTF-8":"ANSI_X3.4-1968"; }

static int global(int bits) {
    for (int i=0;i<6;i++) CHECK(EQ(setlocale(category[i],0),name(bits&mask[i])));
    return 0;
}
static int object(locale_t loc, int bits) {
    CHECK(loc && loc!=LC_GLOBAL_LOCALE);
    for (int i=0;i<6;i++) {
        CHECK(EQ(nl_langinfo_l(NL_LOCALE_NAME(category[i]),loc),name(bits&mask[i])));
    }
    CHECK(EQ(nl_langinfo_l(CODESET,loc),codeset(bits&LC_CTYPE_MASK)));
    return 0;
}
static int current(int bits) {
    for (int i=0;i<6;i++) CHECK(EQ(nl_langinfo(NL_LOCALE_NAME(category[i])),name(bits&mask[i])));
    CHECK(EQ(nl_langinfo(CODESET),codeset(bits&LC_CTYPE_MASK)));
    CHECK(MB_CUR_MAX==((bits&LC_CTYPE_MASK)?4u:1u));
    return 0;
}

static int combinations(void) {
    char saved[256];
    for (int bits=0;bits<64;bits++) {
        for (int i=0;i<6;i++) CHECK(setlocale(category[i],name(bits&mask[i])));
        CHECK(!global(bits) && !current(bits));
        CHECK(strlen(setlocale(LC_ALL,NULL))<sizeof saved);
        strcpy(saved,setlocale(LC_ALL,NULL));
        locale_t copy=duplocale(LC_GLOBAL_LOCALE);
        CHECK(!object(copy,bits));
        CHECK(setlocale(LC_ALL,"C") && !global(0));
        CHECK(uselocale(copy)==LC_GLOBAL_LOCALE && !current(bits));
        CHECK(setlocale(LC_ALL,"C.UTF-8") && !global(63) && !current(bits));
        locale_t snapshot=duplocale(LC_GLOBAL_LOCALE);
        CHECK(!object(snapshot,63));
        CHECK(uselocale(LC_GLOBAL_LOCALE)==copy && !current(63));
        freelocale(snapshot);
        CHECK(setlocale(LC_ALL,saved) && !global(bits) && !current(bits));
        locale_t restored=newlocale(LC_ALL_MASK,saved,0);
        CHECK(!object(restored,bits));
        freelocale(restored);
        for (int change=0;change<64;change++) for (int flag=0;flag<2;flag++) {
            locale_t base=duplocale(copy);
            CHECK(base);
            locale_t changed=newlocale(change,name(flag),base);
            CHECK(!object(changed,flag?(bits|change):(bits&~change)));
            freelocale(changed);
        }
        CHECK(!object(copy,bits) && !global(bits));
        freelocale(copy);
    }
    return 0;
}

static int environment(void) {
    CHECK(!clearenv());
    CHECK(setlocale(LC_ALL,"") && !global(0));
    CHECK(!setenv("LANG","C.utf8",1));
    CHECK(setlocale(LC_ALL,"") && !global(63));
    for (int i=0;i<6;i++) CHECK(!setenv(keys[i],i%2?"POSIX":"",1));
    CHECK(!setenv("LC_ALL","",1));
    CHECK(setlocale(LC_ALL,"") && !global(21));
    locale_t mix=newlocale(LC_ALL_MASK,"",0);
    CHECK(!object(mix,21));
    CHECK(!setenv("LC_ALL","C",1) && setlocale(LC_ALL,"") && !global(0));
    CHECK(!setenv("LC_ALL","C.UTF8",1) && setlocale(LC_TIME,"") && !global(LC_TIME_MASK));
    locale_t x=newlocale(LC_NUMERIC_MASK,"",duplocale(mix));
    CHECK(!object(x,21|LC_NUMERIC_MASK));
    freelocale(x);
    CHECK(!unsetenv("LC_ALL") && !setenv("LC_COLLATE","unavailable",1));
    errno=0;
    CHECK(!setlocale(LC_ALL,"") && errno==ENOENT && !global(LC_TIME_MASK));
    CHECK(!newlocale(LC_ALL_MASK,"",mix) && !object(mix,21));
    CHECK(setlocale(LC_CTYPE,"") && !global(LC_TIME_MASK|LC_CTYPE_MASK));
    x=newlocale(LC_CTYPE_MASK,"",0);
    CHECK(!object(x,LC_CTYPE_MASK));
    freelocale(x);
    CHECK(!setenv("LC_ALL","POSIX",1) && setlocale(LC_ALL,"") && !global(0));
    CHECK(!object(mix,21));
    freelocale(mix);
    return 0;
}

static int bad_names(void) {
    static char long_name[8194];
    memset(long_name,'a',sizeof long_name-1);
    const char *const bad[]={"C.","C.utf","C.UTF-8x","UTF-8","en_XX.UTF-8","/tmp/C","C;C",
        "LC_CTYPE=C;LC_TIME=C","LC_CTYPE=C;LC_CTYPE=C;LC_TIME=C;LC_COLLATE=C;LC_MONETARY=C;LC_MESSAGES=C",long_name};
    CHECK(setlocale(LC_ALL,"C") && setlocale(LC_NUMERIC,"C.UTF-8"));
    locale_t loc=newlocale(LC_CTYPE_MASK,"C.utf-8",0);
    CHECK(!object(loc,LC_CTYPE_MASK));
    CHECK(uselocale(loc)==LC_GLOBAL_LOCALE);
    for (unsigned i=0;i<sizeof bad/sizeof *bad;i++) {
        errno=0;
        CHECK(!setlocale(LC_ALL,bad[i]) && errno==ENOENT);
        errno=0;
        CHECK(!newlocale(LC_ALL_MASK,bad[i],0) && errno==ENOENT);
        CHECK(!global(LC_NUMERIC_MASK) && !current(LC_CTYPE_MASK));
    }
    errno=0;
    CHECK(!setlocale(-1,"C") && errno==EINVAL);
    CHECK(!setlocale(INT_MAX,NULL) && !global(LC_NUMERIC_MASK));
    errno=0;
    CHECK(!newlocale(1<<LC_ALL,"C",0) && errno==EINVAL);
    CHECK(!newlocale(-1,"C",0) && !newlocale(LC_ALL_MASK,NULL,0));
    CHECK(!*nl_langinfo(-1) && !*nl_langinfo(INT_MAX));
    CHECK(uselocale(LC_GLOBAL_LOCALE)==loc);
    freelocale(loc);
    return 0;
}

static int extensions(void) {
    locale_t loc=newlocale(LC_ALL_MASK,"C.UTF-8",0);
    CHECK(loc && EQ(nl_langinfo_l(CRNCYSTR,loc),"-"));
    CHECK(!*nl_langinfo(ERA) && !*nl_langinfo(ERA_D_FMT) && !*nl_langinfo(ALT_DIGITS));
    CHECK(!*nl_langinfo(ERA_T_FMT) && !*nl_langinfo(ERA_D_T_FMT));
    CHECK(!*nl_langinfo(YESSTR) && !*nl_langinfo(NOSTR));
    char *end;
    CHECK(strtol_l(" -42!",&end,10,loc)==-42 && *end=='!');
    CHECK(strtoul_l("0x42!",&end,0,loc)==66 && *end=='!');
    CHECK(strtoll_l("123!",&end,10,loc)==123 && *end=='!');
    CHECK(strtoull_l("111!",&end,2,loc)==7 && *end=='!');
    CHECK(strtod_l("1.5,2",&end,loc)==1.5 && *end==',');
    CHECK(strtof_l("0.25!",&end,loc)==0.25f && *end=='!');
    CHECK(strtold_l("0x1p-2!",&end,loc)==0.25L && *end=='!');
    struct tm t={0};
    char buf[80];
    end=strptime_l("02/29/24 23:15:42!","%Ex %EX",&t,loc);
    CHECK(end && *end=='!' && t.tm_yday==59 && t.tm_wday==4);
    CHECK(strftime_l(buf,sizeof buf,"%Ec %Od %EY",&t,loc));
    CHECK(EQ(buf,"Thu Feb 29 23:15:42 2024 29 2024"));
    CHECK(strftime(buf,sizeof buf,"%Ex %EX",&t) && EQ(buf,"02/29/24 23:15:42"));
    CHECK(strptime_l("18 24","%EC %Oy",&t,loc) && t.tm_year==-76);
    CHECK(strptime_l("24 21","%Oy %EC",&t,loc) && t.tm_year==224);
    CHECK(strptime_l("7","%Ou",&t,loc) && t.tm_wday==0);
    CHECK(!strptime_l("0","%Ou",&t,loc));
    CHECK(!strptime_l("","%E",&t,loc));
    freelocale(loc);
    return 0;
}
static int profiles(void) {
    const char *names[]={"C","C.UTF-8","en_US.UTF-8"};
    for (int i=0;i<729;i++) {
        int n=i,which[6];
        for (int j=0;j<6;j++,n/=3) {
            which[j]=n%3;
            CHECK(setlocale(category[j],names[which[j]]));
        }
        char saved[192];
        CHECK(strlen(setlocale(LC_ALL,NULL))<sizeof saved);
        strcpy(saved,setlocale(LC_ALL,NULL));
        locale_t loc=newlocale(LC_ALL_MASK,saved,NULL);
        CHECK(loc && setlocale(LC_ALL,"C"));
        CHECK(uselocale(loc)==LC_GLOBAL_LOCALE);
        for (int j=0;j<6;j++) {
            CHECK(EQ(setlocale(category[j],NULL),"C"));
            CHECK(EQ(nl_langinfo_l(NL_LOCALE_NAME(category[j]),loc),names[which[j]]));
        }
        struct lconv *c=localeconv();
        CHECK(MB_CUR_MAX==(which[0]?4u:1u));
        CHECK(EQ(c->thousands_sep,which[1]==2?",":"") && EQ(nl_langinfo(THOUSEP),c->thousands_sep));
        CHECK(EQ(c->grouping,which[1]==2?"\3\3":""));
        CHECK(EQ(c->currency_symbol,which[4]==2?"$":""));
        CHECK(EQ(c->int_curr_symbol,which[4]==2?"USD ":"") && c->frac_digits==(which[4]==2?2:CHAR_MAX));
        CHECK(c->int_p_sep_by_space==(which[4]==2?1:CHAR_MAX) && c->int_n_sep_by_space==c->int_p_sep_by_space);
        CHECK(EQ(nl_langinfo(CRNCYSTR),which[4]==2?"-$":"-"));
        CHECK(EQ(nl_langinfo(YESSTR),which[5]==2?"yes":""));
        CHECK(uselocale(LC_GLOBAL_LOCALE)==loc && !*localeconv()->thousands_sep);
        freelocale(loc);
        CHECK(setlocale(LC_ALL,saved) && EQ(setlocale(LC_ALL,0),saved));
    }
    CHECK(!clearenv() && !setenv("LANG","en_US.utf8",1) && !setenv("LC_NUMERIC","C",1));
    CHECK(setlocale(LC_ALL,"") && !*nl_langinfo(THOUSEP) && EQ(nl_langinfo(CRNCYSTR),"-$"));
    CHECK(setlocale(LC_ALL,"C"));
    return 0;
}
/* Any well-formed name selects message catalogs, and nothing else. */
static int selectors(void) {
    static const char *const bad[]={"","fr_FR","fr/FR","../fr",".fr","1","_x","a b","a;b","a=b","\303\251"};
    char saved[400],long_name[258];
    CHECK(!clearenv() && setlocale(LC_ALL,"C") && setlocale(LC_TIME,"C.UTF-8"));
    CHECK(EQ(setlocale(LC_MESSAGES,"fr_FR.UTF-8@euro"),"fr_FR.UTF-8@euro"));
    CHECK(EQ(setlocale(LC_MESSAGES,NULL),"fr_FR.UTF-8@euro") && EQ(nl_langinfo(NL_LOCALE_NAME(LC_MESSAGES)),"fr_FR.UTF-8@euro"));
    CHECK(EQ(nl_langinfo(YESEXPR),"^[yY]") && !*nl_langinfo(YESSTR) && EQ(setlocale(LC_TIME,NULL),"C.UTF-8"));
    snprintf(saved,sizeof saved,"%s",setlocale(LC_ALL,NULL));
    CHECK(strstr(saved,"LC_MESSAGES=fr_FR.UTF-8@euro"));
    locale_t copy=duplocale(LC_GLOBAL_LOCALE),mixed=newlocale(LC_ALL_MASK,saved,(locale_t)0);
    CHECK(copy && mixed && setlocale(LC_ALL,"C") && EQ(setlocale(LC_MESSAGES,NULL),"C"));
    CHECK(EQ(setlocale(LC_ALL,saved),saved) && setlocale(LC_ALL,"C"));
    CHECK(EQ(getlocalename_l(LC_MESSAGES,copy),"fr_FR.UTF-8@euro") && EQ(getlocalename_l(LC_TIME,mixed),"C.UTF-8"));
    const char *all=getlocalename_l(LC_ALL,copy);
    CHECK(all && EQ(all,saved) && EQ(getlocalename_l(LC_ALL,mixed),saved) && EQ(all,saved));
    CHECK(EQ(getlocalename_l(LC_ALL,LC_GLOBAL_LOCALE),"C") && EQ(getlocalename_l(LC_CTYPE,copy),"C"));
    CHECK(!getlocalename_l(-1,copy) && !getlocalename_l(LC_ALL+1,LC_GLOBAL_LOCALE));
    CHECK(uselocale(copy)==LC_GLOBAL_LOCALE && EQ(getlocalename_l(LC_MESSAGES,uselocale((locale_t)0)),"fr_FR.UTF-8@euro"));
    CHECK(EQ(getlocalename_l(LC_MESSAGES,LC_GLOBAL_LOCALE),"C") && uselocale(LC_GLOBAL_LOCALE)==copy);
    copy=newlocale(LC_MESSAGES_MASK,"C",copy);
    CHECK(copy && EQ(getlocalename_l(LC_MESSAGES,copy),"C") && EQ(getlocalename_l(LC_TIME,copy),"C.UTF-8"));
    freelocale(copy);
    freelocale(mixed);

    memset(long_name,'a',sizeof long_name);
    long_name[255]=0;
    CHECK(EQ(setlocale(LC_MESSAGES,long_name),long_name) && setlocale(LC_MESSAGES,"de"));
    long_name[255]='a';
    long_name[256]=0;
    for (size_t i=0;i<=sizeof bad/sizeof *bad;i++) {
        const char *s=i<sizeof bad/sizeof *bad?bad[i]:long_name;
        errno=0;
        if (i>1) CHECK(!setlocale(LC_MESSAGES,s) && errno==ENOENT);
        errno=0;
        if (i>0) CHECK(!setlocale(LC_ALL,s) && errno==ENOENT && !setlocale(LC_CTYPE,s) && !newlocale(LC_ALL_MASK,s,(locale_t)0));
        if (i>0) CHECK(!newlocale(LC_MESSAGES_MASK|LC_TIME_MASK,s,(locale_t)0));
        CHECK(EQ(setlocale(LC_MESSAGES,NULL),"de"));
    }
    CHECK(!setenv("LC_MESSAGES","it",1) && setlocale(LC_ALL,"") && EQ(setlocale(LC_MESSAGES,NULL),"it"));
    CHECK(!unsetenv("LC_MESSAGES") && !setenv("LANG","es",1) && !setlocale(LC_ALL,""));
    CHECK(EQ(setlocale(LC_MESSAGES,""),"es") && EQ(setlocale(LC_CTYPE,NULL),"C") && !clearenv());

    /* Names keep their meaning however many there are. */
    locale_t many[300];
    for (int pass=0;pass<2;pass++) for (int i=0;i<300;i++) {
        char text[32];
        snprintf(text,sizeof text,"x%d",i);
        if (!pass) CHECK((many[i]=newlocale(LC_MESSAGES_MASK,text,(locale_t)0)));
        else CHECK(EQ(getlocalename_l(LC_MESSAGES,many[i]),text));
    }
    for (int i=0;i<12;i++) CHECK(EQ(nl_langinfo(ALTMON_1+i),nl_langinfo(MON_1+i)) && EQ(nl_langinfo(ABALTMON_1+i),nl_langinfo(ABMON_1+i)));
    CHECK(EQ(nl_langinfo(ALTMON_12),"December") && !*nl_langinfo(ALTMON_12+1) && !*nl_langinfo(ABALTMON_1-1));
    CHECK(setlocale(LC_ALL,"C"));
    return 0;
}
int main(void) {
    CHECK(!global(0) && !current(0));
    CHECK(!combinations() && !environment() && !bad_names() && !extensions() && !profiles() && !selectors());
    return 0;
}
