#include <iconv.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FAIL ((size_t)-1)
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"convert line %d\n",__LINE__); _Exit(1); } } while (0)

static void transcode(const char *from,const char *to,const char *a,size_t n,const char *b,size_t m)
{
    iconv_t cd=iconv_open(to,from);
    CHECK(cd!=(iconv_t)-1);
    char buf[128],*out=buf+1,*in=(char *)a;
    memset(buf,0x55,sizeof buf);
    size_t left=n,space=m;
    CHECK(iconv(cd,&in,&left,&out,&space)==0 && !left && !space);
    CHECK(in==a+n && out==buf+m+1 && buf[0]==0x55 && *out==0x55);
    CHECK(!memcmp(buf+1,b,m));
    CHECK(fwrite(buf+1,1,m,stdout)==m);
    CHECK(!iconv_close(cd));
}

/* The run can end on a multibyte lead, at a short output buffer, or
   exactly at the end. No byte outside the converted prefix may change. */
static void boundary(void)
{
    char src[2052],buf[4104];
    iconv_t cd=iconv_open("UTF-16LE","UTF-8");
    CHECK(cd!=(iconv_t)-1);
    for (size_t k=2047;k<=2049;k++) {
        memset(src,'Z',k);
        memcpy(src+k,"\xc2\xa2!",3);
        memset(buf,0x55,sizeof buf);
        char *in=src,*out=buf+1;
        size_t left=k+3,space=2*k-1;
        CHECK(iconv(cd,&in,&left,&out,&space)==FAIL && errno==E2BIG);
        CHECK(left==4 && space==1 && out==buf+2*k-1 && in==src+k-1 && *out==0x55);
        space=6;
        CHECK(!iconv(cd,&in,&left,&out,&space) && !left && !space);
        for (size_t j=0;j<k;j++) CHECK(buf[1+2*j]=='Z' && !buf[2+2*j]);
        CHECK(!memcmp(buf+1+2*k,"\xa2\0!\0",4) && *out==0x55 && buf[0]==0x55);
    }
    CHECK(!iconv_close(cd));
}

/* Every high byte and back. The undefined byte of CP1251 is left out. */
static void single_bytes(void)
{
    const char *const names[]={"ISO-8859-2","CP1251","KOI8-R","ISO-8859-15"};
    for (size_t k=0;k<sizeof names/sizeof *names;k++) {
        iconv_t to=iconv_open("UTF-8",names[k]),from=iconv_open(names[k],"UTF-8");
        CHECK(to!=(iconv_t)-1 && from!=(iconv_t)-1);
        for (int c=128;c<256;c++) {
            if (k==1 && c==0x98) continue;
            char byte=(char)c,text[4],back=0,*in=&byte,*out=text;
            size_t n=1,m=sizeof text;
            CHECK(!iconv(to,&in,&n,&out,&m));
            CHECK(fwrite(text,1,4-m,stdout)==4-m);
            in=text; out=&back; n=4-m; m=1;
            CHECK(!iconv(from,&in,&n,&out,&m) && !n && !m && back==byte);
        }
#ifdef NPK
        int known=0;
        for (int v=0x80;v<0x10000;v++) {
            if (v>=0xd800 && v<0xe000) continue;
            char text[3]={(char)(0xe0|v>>12),(char)(0x80|(v>>6&63)),(char)(0x80|(v&63))},back,*in=text,*out=&back;
            size_t n=3,m=1;
            if (v<0x800) { text[0]=(char)(0xc0|v>>6); text[1]=text[2]; n=2; }
            if (!iconv(from,&in,&n,&out,&m)) known++;
            else CHECK(errno==EILSEQ);
        }
        CHECK(known==(k==1?127:128));
#endif
        CHECK(!iconv_close(to) && !iconv_close(from));
    }
}

int main(void)
{
    boundary();
    single_bytes();
    const char text[]="A\0\xc2\xa2\xe2\x82\xac\xf0\x9f\x98\x80";
    const char small[]="A\0\0\0\xa2\0\xac\x20\x3d\xd8\0\xde";
    const char wide[]="\0\0\0A\0\0\0\0\0\0\0\xa2\0\0\x20\xac\0\x01\xf6\0";
    transcode("UTF-8","UTF-16LE",text,11,small,12);
    transcode("UTF-16LE","UTF-8",small,12,text,11);
    transcode("UTF-8","UTF-32BE",text,11,wide,20);
    transcode("UTF-32BE","UTF-16LE",wide,20,small,12);
    transcode("ISO-8859-1","UTF-8","\0\xe9\xff",3,"\0\xc3\xa9\xc3\xbf",5);
    transcode("UTF-8","ISO-8859-1","\xc3\xa9",2,"\xe9",1);
    transcode("WINDOWS-1252","UTF-8","\x80",1,"\xe2\x82\xac",3);
    transcode("UTF-8","ISO-8859-15","\xe2\x82\xac",3,"\xa4",1);
    transcode("UTF-16","UTF-8","\xfe\xff\0A",4,"A",1);
    iconv_t cd=iconv_open("UTF-16BE","UTF-8");
    CHECK(cd!=(iconv_t)-1);
    char *in=(char *)text,buf[20],*p=buf;
    size_t n=11,m=11;
    memset(buf,0x55,sizeof buf);
    CHECK(iconv(cd,&in,&n,&p,&m)==FAIL && errno==E2BIG);
    CHECK(n==4 && m==3 && in==text+7 && p==buf+8 && *p==0x55);
    n=3;
    CHECK(iconv(cd,&in,&n,&p,&m)==FAIL && errno==EINVAL && n==3 && p==buf+8);
    n=4; m=4;
    CHECK(!iconv(cd,&in,&n,&p,&m) && !m && !n && !memcmp(buf+8,"\xd8\x3d\xde\0",4));
    in="a\xff"; n=2; m=6;
    CHECK(iconv(cd,&in,&n,&p,&m)==FAIL && errno==EILSEQ && n==1 && m==4);
    CHECK(!iconv(cd,NULL,NULL,NULL,NULL) && !iconv_close(cd));
    CHECK(iconv_open("unknown","UTF-8")== (iconv_t)-1 && errno==EINVAL);
    transcode("UTF-8","CP1251","\xd0\x90",2,"\xc0",1);
    transcode("KOI8-R","UTF-8","\xe1",1,"\xd0\x90",2);
    transcode("ISO-8859-2","UTF-8","\xa1",1,"\xc4\x84",2);
#ifdef NPK
    cd=iconv_open("UTF-32","UTF-16");
    CHECK(cd!=(iconv_t)-1);
    for (int i=0;i<2;i++) {
        char *x=i?"\xff\xfeZ\0":"\xfe\xff\0Z";
        p=buf; n=4; m=3;
        CHECK(iconv(cd,&x,&n,&p,&m)==FAIL && errno==E2BIG && n==2 && p==buf);
        m=4;
        CHECK(iconv(cd,&x,&n,&p,&m)==FAIL && errno==E2BIG && n==2 && p==buf+4);
        m=4;
        CHECK(!iconv(cd,&x,&n,&p,&m) && !n && !m && !memcmp(buf,"\xff\xfe\0\0Z\0\0\0",8));
        CHECK(!iconv(cd,NULL,NULL,NULL,NULL));
    }
    CHECK(!iconv_close(cd));
    cd=iconv_open("ASCII","UTF-8");
    p=buf; in=(char *)text; n=11; m=12;
    CHECK(iconv(cd,&in,&n,&p,&m)==FAIL && errno==EILSEQ && n==9 && m==10);
    CHECK(!iconv_close(cd));
#endif
    return 0;
}
