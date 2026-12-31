/* Common scalar and streaming contracts, plus the strict npklibc profile. */
#define _GNU_SOURCE
#include <errno.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <uchar.h>
#include <wchar.h>

#define CHECK(e) do { if (!(e)) { fprintf(stderr,"multibyte line %d: %s\n",__LINE__,#e); return 1; } } while (0)
#define INVALID ((size_t)-1)
#define PART ((size_t)-2)
#define MORE ((size_t)-3)

static size_t reference(unsigned v, unsigned char *b) {
    if (v < 0x80) { b[0]=v; return 1; }
    if (v < 0x800) { b[0]=0xc0+v/64; b[1]=0x80+v%64; return 2; }
    if (v < 0x10000) {
        b[0]=0xe0+v/4096; b[1]=0x80+v/64%64; b[2]=0x80+v%64;
        return 3;
    }
    b[0]=0xf0+v/262144; b[1]=0x80+v/4096%64;
    b[2]=0x80+v/64%64; b[3]=0x80+v%64;
    return 4;
}

static int scalars(void) {
    unsigned char b[4];
    char out[8];
    mbstate_t in={0}, back={0};
    unsigned count=0;
    for (unsigned v=0;v<=0x10ffff;v++) {
        if (v>=0xd800 && v<=0xdfff) continue;
        size_t n=reference(v,b);
        out[n]='!';
        CHECK(wcrtomb(out,v,&back)==n && !memcmp(out,b,n) && out[n]=='!');
        wchar_t w=-1;
        CHECK(mbrtowc(&w,out,n,&in)==(v?n:0) && w==(wchar_t)v);
        CHECK(mbsinit(&in) && mbsinit(&back));
        if (v%4093==0 || v==0x10ffff) CHECK(fwrite(out,1,n,stdout)==n);
        count++;
    }
    CHECK(count==1112064);
    return 0;
}

static int splits(void) {
    static const unsigned values[]={0,1,127,128,255,2047,2048,0x20ac,0xd7ff,0xe000,0xffff,
        0x10000,0x1f30d,0x40000,0x10ffff};
    for (unsigned j=0;j<sizeof values/sizeof *values;j++) {
        unsigned v=values[j];
        unsigned char b[4];
        size_t n=reference(v,b);
        const char *s=(const char *)b;
        for (size_t i=0;i<n;i++) {
            mbstate_t st={0}, back={0};
            wchar_t w=123;
            CHECK(mbrtowc(&w,s,i,&st)==PART && w==123 && !!mbsinit(&st)==(i==0));
            mbstate_t copy=st;
            CHECK(mbrtowc(&w,s+i,n-i,&st)==(v?n-i:0) && w==(wchar_t)v && mbsinit(&st));
            CHECK(mbrlen(s+i,n-i,&copy)==(v?n-i:0) && mbsinit(&copy));
            char32_t c=0;
            CHECK(mbrtoc32(&c,s,i,&st)==PART && mbrtoc32(&c,s+i,n-i,&st)==(v?n-i:0) && c==v);
            char out[8];
            CHECK(c32rtomb(out,c,&back)==n && !memcmp(out,s,n));
            char16_t a=0, low=0;
            CHECK(mbrtoc16(&a,s,i,&st)==PART && mbrtoc16(&a,s+i,n-i,&st)==(v?n-i:0));
            if (v>=65536) {
                CHECK(a==0xd800+(v-65536)/1024 && !mbsinit(&st));
                CHECK(mbrtoc16(&low,"z",0,&st)==MORE && low==0xdc00+v%1024);
                CHECK(c16rtomb(out,a,&back)==0 && !mbsinit(&back));
                CHECK(c16rtomb(out,low,&back)==4 && !memcmp(out,s,4));
            } else {
                CHECK(a==v && c16rtomb(out,a,&back)==n && !memcmp(out,s,n));
            }
            CHECK(mbsinit(&st) && mbsinit(&back));
#ifdef NPKLIBC
            char8_t octet;
            CHECK(mbrtoc8(&octet,s,i,&st)==PART && mbrtoc8(&octet,s+i,n-i,&st)==(v?n-i:0));
            for (size_t k=0;k<n;k++) {
                if (k) CHECK(mbrtoc8(&octet,"x",0,&st)==MORE);
                CHECK(octet==b[k] && c8rtomb(out,octet,&back)==(k+1==n?n:0));
            }
            CHECK(mbsinit(&st) && mbsinit(&back) && !memcmp(out,s,n));
#endif
        }
        CHECK(mblen(s,n)==(int)(v?n:0));
        wchar_t w=-1;
        char buf[8];
        CHECK(mbtowc(&w,s,n)==(int)(v?n:0) && w==(wchar_t)v);
        CHECK(wctomb(buf,w)==(int)n && !memcmp(s,buf,n));
    }
    return 0;
}

static int strings(void) {
    const char *s="A\xc3\xa9\xe2\x82\xac\xf0\x9f\x8c\x8d";
    const wchar_t text[]={65,233,0x20ac,0x1f30d,0};
    size_t offset[]={0,1,3,6,10};
    char out[20];
    wchar_t w[8];
    mbstate_t st={0};
    CHECK(mbstowcs(NULL,s,0)==4 && wcstombs(NULL,text,0)==10);
    CHECK(mbstowcs(w,s,5)==4 && !memcmp(w,text,sizeof text));
    CHECK(wcstombs(out,text,11)==10 && !strcmp(out,s));
    for (size_t cap=0;cap<=11;cap++) {
        const wchar_t *p=text;
        size_t i=0;
        while (i<4 && offset[i+1]<=cap) i++;
        memset(out,'!',sizeof out);
        CHECK(wcsrtombs(NULL,&p,cap,&st)==10 && p==text);
        CHECK(wcsrtombs(out,&p,cap,&st)==offset[i]);
        CHECK(!memcmp(out,s,offset[i]) && out[cap]=='!');
        if (cap==11) CHECK(!p && !out[10]);
        else {
            CHECK(p==text+i && out[offset[i]]=='!');
            CHECK(wcsrtombs(out+offset[i],&p,11-offset[i],&st)==10-offset[i] && !p && !strcmp(out,s));
        }
    }
    for (size_t cap=0;cap<=5;cap++) {
        const char *p=s;
        CHECK(mbsrtowcs(NULL,&p,cap,&st)==4 && p==s);
        w[cap]=-1;
        CHECK(mbsrtowcs(w,&p,cap,&st)==(cap<5?cap:4) && w[cap]==-1);
        if (cap<=4) {
            CHECK(p==s+offset[cap]);
            CHECK(mbsrtowcs(w+cap,&p,5-cap,&st)==4-cap);
        }
        CHECK(!p && !memcmp(w,text,sizeof text));
    }
    const wchar_t *q=text;
    CHECK(wcsnrtombs(out,&q,2,12,&st)==3 && q==text+2 && !memcmp(out,s,3));
    const char *p=s;
    CHECK(mbsnrtowcs(w,&p,6,5,&st)==3 && p==s+6 && !memcmp(w,text,3*sizeof *w));
    p="ab\xff";
    const char *start=p;
    errno=0;
    CHECK(mbsrtowcs(w,&p,5,&st)==INVALID && p==start+2 && errno==EILSEQ);
    return 0;
}

static int strict(void) {
#ifdef NPKLIBC
    /* Classify every two-byte prefix independently of the decoder state.
       Single bytes stop without inspecting the second byte. */
    for (int a=0;a<256;a++) for (int b=0;b<256;b++) {
        char pair[]={(char)a,(char)b};
        int lo=a==0xe0?0xa0:a==0xf0?0x90:0x80;
        int hi=a==0xed?0x9f:a==0xf4?0x8f:0xbf;
        int possible=a>=0xc2 && a<=0xf4 && lo<=b && b<=hi;
        size_t want=a<128?(a?1:0):!possible?INVALID:a<0xe0?2:PART;
        mbstate_t state={0};
        errno=0;
        CHECK(mbrlen(pair,2,&state)==want && !!mbsinit(&state)==(want!=PART));
        CHECK(errno==(want==INVALID?EILSEQ:0));
    }
    const char *bad[]={"\x80","\xbf","\xc0","\xc1","\xf5","\xff","\xe0\x9f","\xed\xa0",
                       "\xf0\x8f","\xf4\x90","\xc2x","\xe2\x82x","\xf0\x90\x80x"};
    for (size_t i=0;i<sizeof bad/sizeof *bad;i++) {
        const char *s=bad[i];
        for (size_t j=0;j<strlen(s);j++) {
            mbstate_t st={0};
            wchar_t v=77;
            CHECK(mbrtowc(&v,s,j,&st)==PART);
            errno=0;
            CHECK(mbrtowc(&v,s+j,strlen(s)-j,&st)==INVALID && errno==EILSEQ && v==77 && mbsinit(&st));
            CHECK(mbrtowc(&v,"X",1,&st)==1 && v=='X');
        }
    }
    const wchar_t invalid[]={-1,0xd800,0xdfff,0x110000,0x7fffffff};
    char out[8];
    mbstate_t st={0};
    for (size_t i=0;i<sizeof invalid/sizeof *invalid;i++) {
        out[0]='!';
        errno=0;
        CHECK(wcrtomb(out,invalid[i],&st)==INVALID && errno==EILSEQ && out[0]=='!');
        CHECK(c32rtomb(out,invalid[i],&st)==INVALID && mbsinit(&st));
        const wchar_t text[]={'A',invalid[i],0}, *p=text;
        CHECK(wcsrtombs(out,&p,sizeof out,&st)==INVALID && p==text+1 && errno==EILSEQ);
    }
    CHECK(c16rtomb(out,0xdc00,&st)==INVALID && errno==EILSEQ);
    CHECK(!c16rtomb(out,0xd800,&st) && c16rtomb(out,'x',&st)==INVALID && mbsinit(&st));
    CHECK(c8rtomb(out,0xc0,&st)==INVALID && errno==EILSEQ);
    CHECK(!c16rtomb(out,0xd800,&st) && c16rtomb(NULL,0xdc00,&st)==INVALID && mbsinit(&st));
    CHECK(!c8rtomb(out,0xc2,&st) && c8rtomb(NULL,0x80,&st)==INVALID && mbsinit(&st));
    CHECK(mbrtoc16(NULL,"\xf0\x90\x80\x80",4,&st)==4 && !mbsinit(&st));
    CHECK(mbrtoc16(NULL,"!",1,&st)==MORE && mbsinit(&st));
    CHECK(mbrtowc(NULL,"\xf0",1,&st)==PART && mbrtowc(NULL,NULL,0,&st)==INVALID && mbsinit(&st));
    CHECK(mbrtowc(NULL,"\xc2",1,NULL)==PART && mbrlen("A",1,NULL)==1);
    CHECK(mbrtoc32(NULL,"B",1,NULL)==1 && mbrtowc(NULL,"\x80",1,NULL)==1);
    const char *s="a\xe2\x82\xac!", *p=s;
    wchar_t w[6];
    CHECK(mbsnrtowcs(w,&p,3,5,&st)==1 && p==s+3 && !mbsinit(&st));
    CHECK(mbsrtowcs(NULL,&p,0,&st)==2 && p==s+3 && !mbsinit(&st));
    CHECK(mbsrtowcs(w,&p,5,&st)==2 && !p && w[0]==0x20ac && w[1]=='!' && !w[2]);
    locale_t c=newlocale(LC_ALL_MASK,"C",0);
    CHECK(c && uselocale(c)==LC_GLOBAL_LOCALE);
    CHECK(mbrlen("\xc2\x80",2,&st)==INVALID && wcrtomb(out,128,&st)==INVALID);
    CHECK(btowc(255)==WEOF && wctob(0xdfff)==EOF);
    CHECK(uselocale(LC_GLOBAL_LOCALE)==c && mbrlen("\xc2\x80",2,&st)==2);
    freelocale(c);
#endif
    return 0;
}
int main(void) {
    CHECK(setlocale(LC_ALL,"C.UTF-8") && mbsinit(NULL));
    CHECK(btowc(EOF)==WEOF && wctob(WEOF)==EOF && btowc(255)==WEOF && wctob(128)==EOF);
    for (int i=0;i<128;i++) CHECK(btowc(i)==(unsigned)i && wctob(i)==i);
    CHECK(!mblen(NULL,0) && !mbtowc(NULL,NULL,0) && !wctomb(NULL,0));
    mbstate_t st={0};
    CHECK(mbrtowc(NULL,NULL,0,&st)==0 && wcrtomb(NULL,'x',&st)==1);
    CHECK(!splits() && !strings() && !strict() && !scalars());
    return fflush(stdout)!=0;
}
