#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <locale.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>

#define CHECK(e) do { if (!(e)) { fprintf(stderr,"wide_format line %d: %s\n",__LINE__,#e); return 1; } } while (0)

static int output(FILE *f,wchar_t *buf,const wchar_t *format,...) {
    va_list ap;
    va_start(ap,format);
    int rc=buf ? vswprintf(buf,128,format,ap) : f ? vfwprintf(f,format,ap) : vwprintf(format,ap);
    va_end(ap);
    return rc;
}

static int input(FILE *f,const wchar_t *s,const wchar_t *format,...) {
    va_list ap;
    va_start(ap,format);
    int rc=s ? vswscanf(s,format,ap) : f ? vfwscanf(f,format,ap) : vwscanf(format,ap);
    va_end(ap);
    return rc;
}

static int formatting(void) {
    wchar_t w[128];
    int n=-1;
    int len=output(NULL,w,L"中:%lc %4.2ls %-4.2s %c %% %n%+06d",0x1f30d,L"é中!", "é中!",'Q',&n,-42);
    CHECK(!wcscmp(w,L"中:🌍   é中 é中   Q % -00042"));
    CHECK(len==(int)wcslen(w) && n==len-6);
    CHECK(swprintf(w,128,L"%lc%c%ls",0,'Z',L"é")==3 && !w[0] && w[1]=='Z' && w[2]==0xe9 && !w[3]);
    CHECK(swprintf(w,3,L"%ls",L"中é")==2 && !wcscmp(w,L"中é"));
    CHECK(swprintf(w,2,L"%ls",L"中é")<0);
    CHECK(swprintf(w,128,L"%#x:%*.*f/%.2Lf",0xabc,7,2,1.25,3.5L)==18);
    CHECK(!wcscmp(w,L"0xabc:   1.25/3.50"));
    CHECK(output(NULL,w,L"%d%d%d%d%d%d%d%d %.1f %.2Lf %ls",1,2,3,4,5,6,7,8,1.25,2.75L,L"中")==19);
    CHECK(!wcscmp(w,L"12345678 1.2 2.75 中"));
    char b[32];
    CHECK(snprintf(b,sizeof b,"%.4ls:%lc%n",L"é中!",(wint_t)0x1f30d,&n)==7);
    CHECK(n==7 && !strcmp(b,"é:🌍"));
    CHECK(snprintf(b,sizeof b,"[%7.5ls]",L"é中!")==9 && !strcmp(b,"[  é中]"));
    CHECK(snprintf(b,sizeof b,"%lc!",(wint_t)0)==2 && b[0]==0 && b[1]=='!' && b[2]==0);
    for (int i=-512;i<512;i++) {
        int value,n2;
        double d;
        len=swprintf(w,128,L"中%+08d/%.3f%n",i,i/8.0,&n);
        CHECK(n==len && len>10);
        CHECK(swscanf(w,L"中%d/%lf%n",&value,&d,&n2)==2 && n2==n && value==i && d==i/8.0);
        CHECK(wprintf(L"%ls\n",w)==len+1);
    }
    return 0;
}

static int scanning(void) {
    wchar_t w[16], ch;
    char bytes[32];
    int n;
    long x;
    long double d;
    CHECK(input(NULL,L"  -0x2a 0x1.cp+1 é中!X",L"%li %Lf %2ls%n%lc",&x,&d,w,&n,&ch)==4);
    CHECK(x==-42 && d==3.5L && !wcscmp(w,L"é中") && ch=='!' && n==19);
    CHECK(swscanf(L"é中🌍!",L"%2s%n%lc",bytes,&n,&ch)==2 && !strcmp(bytes,"é中") && n==2 && ch==0x1f30d);
    memset(bytes,'?',sizeof bytes);
    CHECK(swscanf(L"🌍!",L"%c%n",bytes,&n)==1 && n==1 && !memcmp(bytes,"🌍?",5));
    CHECK(swscanf(L"Ω中!",L"%l[^!]%n",w,&n)==1 && n==2 && !wcscmp(w,L"Ω中"));
    CHECK(swscanf(L"abc7",L"%l[a-z]%lc",w,&ch)==2 && !wcscmp(w,L"abc") && ch=='7');
    CHECK(swscanf(L"42ı",L"%ld%lc",&x,&ch)==2 && x==42 && ch==0x131);
    CHECK(swscanf(L"　-75/中",L"%ld/%*lc%n",&x,&n)==1 && x==-75 && n==6);
    CHECK(swscanf(L"",L"%lc",&ch)==EOF && swscanf(L"!",L"%ld",&x)==0);
    /* musl 1.2.5 limits %lc by input bytes. Check complete characters here. */
#if defined(__GLIBC__) || defined(NPKLIBC)
    CHECK(sscanf("é中!", "%lc%lc%n",w,&ch,&n)==2 && w[0]==0xe9 && ch==0x4e2d && n==5);
#endif
    CHECK(sscanf("é中 !", "%ls%n",w,&n)==1 && n==5 && !wcscmp(w,L"é中"));
    return 0;
}

static int streams(void) {
    FILE *f=tmpfile();
    CHECK(f && fwprintf(f,L"%ls %d",L"中",42)==4);
    CHECK(output(f,NULL,L"🌍%c %.2f",'X',2.25)==7);
    rewind(f);
    int n,v;
    wchar_t w[8];
    double d;
    CHECK(fwscanf(f,L"%7ls %d%n",w,&v,&n)==2 && !wcscmp(w,L"中") && v==42 && n==4);
    CHECK(getwc(f)==0x1f30d && input(f,NULL,L"X %lf",&d)==1 && d==2.25);
    CHECK(!fclose(f));
    wchar_t *buf=NULL;
    size_t size=0;
    f=open_wmemstream(&buf,&size);
    CHECK(f && fwprintf(f,L"🌍 %s %ls %06d%n","é",L"中",42,&n)==12 && n==12);
    CHECK(!fclose(f) && size==12 && !wcscmp(buf,L"🌍 é 中 000042"));
    free(buf);

    int p[2];
    CHECK(!pipe(p) && write(p[1],"é中 42!",9)==9 && !close(p[1]));
    CHECK(dup2(p[0],0)==0 && !close(p[0]));
    CHECK(getwchar()==0xe9 && wscanf(L"%lc",w)==1 && w[0]==0x4e2d);
    CHECK(input(NULL,NULL,L"%d",&v)==1 && v==42 && getwchar()=='!');
    CHECK(putwchar(0x1f30d)==0x1f30d && output(NULL,NULL,L" %d\n",v)==4);
    return 0;
}

#ifdef NPKLIBC
static int limits(void) {
    int n=-1, value;
    wchar_t w[24]={1,2,3,4};
    char bytes[32];
    CHECK(swprintf(w,0,L"%n",&n)<0 && n==-1 && w[0]==1);
    CHECK(swprintf(w,3,L"abcd%n",&n)<0 && n==-1 && w[2]==0 && w[3]==4);
    CHECK(swprintf(w,1,L"")==0 && !w[0]);
    errno=0;
    CHECK(swprintf(w,8,L"%*d",INT_MIN,42)<0 && errno==EOVERFLOW);
    CHECK(swprintf(w,8,L"%.*s",0,"\xff")==0 && !*w);
    CHECK(swprintf(w,8,L"%.1s","A\xff")==1 && !wcscmp(w,L"A"));
    CHECK(swprintf(w,8,L"%s","\xed\xa0\x80")<0 && errno==EILSEQ);
    errno=0;
    CHECK(swprintf(w,8,L"%c",255)<0 && errno==EILSEQ);
    CHECK(swprintf(w,8,L"%S%C",L"é",0x4e2d)==2 && !wcscmp(w,L"é中"));
    wchar_t invalid[]={0xd800,0};
    errno=0;
    CHECK(snprintf(bytes,sizeof bytes,"%ls",invalid)<0 && errno==EILSEQ);
    CHECK(snprintf(bytes,sizeof bytes,"%.0ls",invalid)==0 && !bytes[0]);
    for (int i=0;i<=10;i++) {
        memset(bytes,'!',sizeof bytes);
        CHECK(snprintf(bytes,i,"%ls",L"é中🌍")==9 && bytes[i]=='!');
        if (i) CHECK(!memcmp(bytes,"é中🌍",i-1) && !bytes[i-1]);
    }
    char *text=NULL;
    CHECK(asprintf(&text,"%lc/%ls",0x4e2d,L"é🌍")==10 && !strcmp(text,"中/é🌍"));
    free(text);
    CHECK(swscanf(L"中ΩΩβ",L"%*lc%l[Α-Ω]%n",w,&n)==1 && !wcscmp(w,L"ΩΩ") && n==3);
    CHECK(swscanf(L"é中🌍",L"%[^🌍]%n",bytes,&n)==1 && !strcmp(bytes,"é中") && n==2);
    CHECK(sscanf("A中!","%2ls%n",w,&n)==1 && n==4 && !wcscmp(w,L"A中"));
    CHECK(sscanf("é中!","%l[é中]%n",w,&n)==1 && n==5 && !wcscmp(w,L"é中"));
    errno=0;
    CHECK(sscanf("\xf0\x9f","%lc",w)==EOF && errno==EILSEQ);
    CHECK(sscanf("1 \xff","%d %lc",&value,w)==1 && value==1 && errno==EILSEQ);
    CHECK(setlocale(LC_CTYPE,"C"));
    errno=0;
    CHECK(swscanf(L"é",L"%s",bytes)==EOF && errno==EILSEQ);
    CHECK(setlocale(LC_CTYPE,"C.UTF-8"));
    FILE *f=tmpfile();
    CHECK(f && fwide(f,-1)<0 && fwprintf(f,L"x")<0 && fwscanf(f,L"%d",&value)==EOF);
    CHECK(ferror(f) && errno==EINVAL && ftell(f)==0 && !fclose(f));

    int p[2];
    CHECK(!pipe2(p,O_NONBLOCK));
    f=fdopen(p[0],"r");
    CHECK(f && write(p[1],"é中",5)==5);
    CHECK(fwscanf(f,L"%2ls%n",w,&n)==1 && n==2 && !wcscmp(w,L"é中") && !ferror(f));
    CHECK(write(p[1],"12🌍",6)==6 && fwscanf(f,L"%d",&value)==1 && value==12);
    CHECK(fgetwc(f)==0x1f30d && !ferror(f));
    CHECK(!close(p[1]) && !fclose(f));
    CHECK(!pipe2(p,O_NONBLOCK));
    f=fdopen(p[0],"r");
    CHECK(f && write(p[1],"ab🌍",6)==6);
    CHECK(fscanf(f,"%l[a-z]%n",w,&n)==1 && n==2 && !wcscmp(w,L"ab"));
    CHECK(fscanf(f,"%d",&value)==0);  /* Must put the lead byte back ahead of the tail. */
    CHECK(fread(bytes,1,4,f)==4 && !memcmp(bytes,"🌍",4) && !ferror(f));
    CHECK(!close(p[1]) && !fclose(f));
    return 0;
}
#endif

int main(void) {
    CHECK(setlocale(LC_ALL,"C.UTF-8"));
    CHECK(!formatting() && !scanning() && !streams());
#ifdef NPKLIBC
    CHECK(!limits());
#endif
    CHECK(!fflush(stdout));
    return 0;
}
