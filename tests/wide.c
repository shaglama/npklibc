#define _GNU_SOURCE
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#define CHECK(e) do { if (!(e)) { fprintf(stderr,"wide line %d: %s\n",__LINE__,#e); return 1; } } while (0)

static int classify(locale_t u) {
    CHECK(!wctype("ALPHA") && !wctrans("upper"));
    CHECK(!iswalpha(WEOF) && !iswprint(WEOF) && towlower(WEOF)==WEOF && towupper(WEOF)==WEOF);
    CHECK(wcwidth(0)==0 && wcwidth(10)==-1 && wcwidth(0x301)==0 && wcwidth(0x4e2d)==2);
    wchar_t columns[]={'A',0x301,0x4e2d,'\n',0};
    CHECK(wcswidth(columns,3)==3 && wcswidth(columns,4)==-1);
    for (int i=0;i<128;i++) {
#define CLASS(name) do { \
        wctype_t d=wctype(#name), e=wctype_l(#name,u); \
        CHECK(d && e && !!isw##name(i)==!!iswctype(i,d)); \
        CHECK(!!isw##name##_l(i,u)==!!iswctype_l(i,e,u)); \
        CHECK(!!isw##name(i)==!!isw##name##_l(i,u)); \
    } while (0)
        CLASS(alnum); CLASS(alpha); CLASS(blank); CLASS(cntrl);
        CLASS(digit); CLASS(graph); CLASS(lower); CLASS(print);
        CLASS(punct); CLASS(space); CLASS(upper); CLASS(xdigit);
#undef CLASS
    }
    unsigned points[]={0,9,32,'A','b','7','!',127,0xc9,0xe9,0x3a9,0x3c9,0x410,0x430,0x4e2d};
    for (unsigned i=0;i<sizeof points/sizeof *points;i++) {
        wint_t c=points[i];
        CHECK(towctrans(c,wctrans("tolower"))==towlower(c));
        CHECK(towctrans_l(c,wctrans_l("toupper",u),u)==towupper(c));
        CHECK(towlower_l(c,u)==towlower(c) && towupper_l(c,u)==towupper(c));
        unsigned data[]={!!iswalpha(c),!!iswspace(c),!!iswprint(c),towlower(c),towupper(c),wcwidth(c)};
        CHECK(fwrite(data,1,sizeof data,stdout)==sizeof data);
    }
    wchar_t a[]={0x3a9,'A',0}, b[]={0x3c9,'a',0};
    CHECK(!wcscasecmp(a,b) && !wcsncasecmp(a,b,1));
    CHECK(!wcscasecmp_l(a,b,u) && !wcsncasecmp_l(a,b,1,u));
#ifdef NPKLIBC
    locale_t c=newlocale(LC_ALL_MASK,"C",0);
    CHECK(c && uselocale(c)==LC_GLOBAL_LOCALE);
    CHECK(!iswalpha(0x3a9) && !iswalpha_l(0x3a9,c) && iswalpha_l(0x3a9,u));
    CHECK(wcwidth(0x4e2d)==-1 && towlower(0x3a9)==0x3a9 && towlower_l(0x3a9,u)==0x3c9);
    CHECK(wcscasecmp(a,b)<0 && !wcscasecmp_l(a,b,u));
    CHECK(uselocale(LC_GLOBAL_LOCALE)==c && !wcscasecmp(a,b));
    CHECK(!iswctype_l(0x3a9,wctype_l("alpha",c),c) && towupper_l(0x3c9,c)==0x3c9);
    CHECK(!iswctype_l(WEOF,wctype_l("print",u),u) && towupper_l(WEOF,u)==WEOF);
    CHECK(towctrans_l(0xe9,wctrans_l("toupper",c),c)==0xe9);
    freelocale(c);
#endif
    return 0;
}

static int strings(locale_t loc) {
    const wchar_t s[]={0x4e2d,'a',0x3c9,'a',0}, sep[]={'a',0}, other[]={0x4e2d,'a','z',0};
    wchar_t a[20],b[20];
    CHECK(wcslen(s)==4 && wcsnlen(s,3)==3 && wcsnlen(s,(size_t)-1)==4);
    CHECK(wcschr(s,'a')==s+1 && wcsrchr(s,'a')==s+3 && wcschr(s,0)==s+4 && !wcschr(s,1));
    CHECK(wcsrchr(s,0)==s+4 && !wcsrchr(s,1));
    CHECK(wcsspn(s,other)==2 && wcscspn(s,sep)==1 && wcspbrk(s,sep)==s+1 && !wcspbrk(s,s+4));
    CHECK(!wcsncmp(s,other,2) && wcscmp(s,other)>0 && wcscoll(s,other)>0 && wcscoll_l(other,s,loc)<0);
    CHECK(wcsxfrm(NULL,s,0)==4 && wcsxfrm_l(b,s,5,loc)==4 && !wcscmp(b,s));
    CHECK(wmemset(a,42,20)==a && wmemcpy(a,s,5)==a && !wmemcmp(a,s,5) && a[5]==42);
    CHECK(wmemchr(a,42,20)==a+5 && !wmemchr(a,42,5));
    CHECK(wmemmove(a+1,a,5)==a+1 && !wmemcmp(a+1,s,5));
    CHECK(wmemmove(a,a+1,5)==a && !wmemcmp(a,s,5));
    CHECK(wcscpy(a,s)==a && wcscat(a,sep)==a && wcsncat(a,other,2)==a && wcslen(a)==7);
    CHECK(wcpcpy(b,s)==b+4 && !wcscmp(b,s));
    for(size_t n=0;n<=7;n++) {
        wmemset(a,42,10);
        wmemset(b,42,10);
        CHECK(wcpncpy(a,s,n)==a+(n<4?n:4) && a[n]==42);
        CHECK(wcsncpy(b,s,n)==b && !wmemcmp(a,b,10));
        for(size_t j=0;j<n;j++) CHECK(a[j]==(j<4?s[j]:0));
        CHECK(wcsxfrm(a,s,n)==4 && a[n]==42);
        if (n>4) CHECK(!wcscmp(a,s));
    }
    wchar_t *copy=wcsdup(s), *state=NULL;
    CHECK(copy && copy!=s && !wcscmp(copy,s));
    CHECK(wcstok(copy,sep,&state)==copy && !copy[1]);
    CHECK(wcstok(NULL,sep,&state)==copy+2 && !copy[3]);
    CHECK(!wcstok(NULL,sep,&state));
    free(copy);
#ifdef NPKLIBC
    CHECK(wcschrnul(s,9)==s+4 && wmempcpy(a,s,5)==a+5 && !wcscmp(a,s));
    CHECK(wcswcs(s,s+2)==s+2);
    int lo=WCHAR_MIN, hi=WCHAR_MAX;
    CHECK(wmemcmp(&lo,&hi,1)<0 && wmemcmp(&hi,&lo,1)>0);
#endif
    return 0;
}

static void bits(wchar_t *s,unsigned v) {
    while (v>1) { *s++=(v&1)?0x4e2d:0x3a9; v>>=1; }
    *s=0;
}
static int search(void) {
    wchar_t s[10], word[8];
    for(unsigned i=1;i<512;i++) {
        bits(s,i);
        for(unsigned j=1;j<64;j++) {
            bits(word,j);
            const wchar_t *match=NULL;
            for(size_t k=0;;k++) {
                size_t n=0;
                while(word[n] && s[k+n]==word[n]) n++;
                if(!word[n]) { match=s+k; break; }
                if(!s[k]) break;
            }
            CHECK(wcsstr(s,word)==match);
        }
    }
    static wchar_t big[65538], tail[8194];
    wmemset(big,'a',65536);
    wmemset(tail,'a',8192);
    big[65536]='b'; tail[8192]='b';
    CHECK(wcsstr(big,tail)==big+65536-8192);
    return 0;
}
int main(void) {
    CHECK(setlocale(LC_ALL,"C.UTF-8"));
    locale_t u=newlocale(LC_ALL_MASK,"C.UTF-8",0);
    CHECK(u && !classify(u) && !strings(u) && !search());
    freelocale(u);
    return fflush(stdout)!=0;
}
