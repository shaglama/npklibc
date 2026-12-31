#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>
#define CHECK(e) do { if (!(e)) { fprintf(stderr,"wide_io line %d: %s\n",__LINE__,#e); return 1; } } while (0)

static int positions(void) {
    FILE *f=tmpfile();
    CHECK(f && fwide(f,0)==0 && fwide(f,7)>0 && fwide(f,-1)>0);
    CHECK(setlocale(LC_CTYPE,"C"));
    CHECK(fputws(L"Aé中🌍\n",f)>=0 && putwc(0,f)==0 && fputwc('!',f)=='!');
    CHECK(!fflush(f) && ftell(f)==13);
    rewind(f);
    CHECK(getwc(f)=='A' && fgetwc(f)==0xe9);
    fpos_t saved;
    CHECK(!fgetpos(f,&saved) && fgetwc(f)==0x4e2d);
    CHECK(!fsetpos(f,&saved) && fgetwc(f)==0x4e2d);
    CHECK(ungetwc(0x4e2d,f)==0x4e2d && fgetwc(f)==0x4e2d);
    wchar_t line[8];
    CHECK(fgetws(line,8,f)==line && !wcscmp(line,L"🌍\n"));
    CHECK(fgetwc(f)==0 && getwc(f)=='!' && getwc(f)==WEOF && feof(f));
    CHECK(ungetwc(WEOF,f)==WEOF && ungetwc('X',f)=='X' && !feof(f) && getwc(f)=='X');
    CHECK(!fclose(f) && setlocale(LC_CTYPE,"C.UTF-8"));
    puts("wide positions");
    return 0;
}

static int memory(void) {
    wchar_t *buf=NULL;
    size_t size=0;
    FILE *f=open_wmemstream(&buf,&size);
    CHECK(f && fwide(f,0)>0 && fputws(L"é中🌍",f)>=0);
    CHECK(!fflush(f) && size==3 && !wcscmp(buf,L"é中🌍"));
    CHECK(!fseek(f,1,SEEK_SET) && fputwc('Q',f)=='Q' && !fflush(f));
    CHECK(size==2 && buf[0]==0xe9 && buf[1]=='Q');
    CHECK(!fseek(f,7,SEEK_SET) && fputwc('Z',f)=='Z');
    for (int i=0;i<5000;i++) CHECK(putwc(0x4e2d,f)==0x4e2d);
    CHECK(!fclose(f) && size==5008 && buf[2]==0x1f30d && buf[7]=='Z' && !buf[size]);
    for (int i=3;i<7;i++) CHECK(buf[i]==0);
    for (int i=8;i<5008;i++) CHECK(buf[i]==0x4e2d);
    free(buf);
    puts("wide memory");
    return 0;
}

#ifdef NPKLIBC
static int orientation(void) {
    FILE *f=tmpfile();
    CHECK(f && fwide(f,0)==0 && fputc('X',f)=='X' && fwide(f,0)<0);
    errno=0;
    CHECK(fputwc('!',f)==WEOF && ferror(f) && errno==EINVAL && ftell(f)==1);
    CHECK(freopen(NULL,"w+",f)==f && !ferror(f) && fwide(f,0)==0);
    char one;
    CHECK(!setvbuf(f,&one,_IOFBF,1) && fputws(L"é中🌍\n",f)>=0 && fwide(f,0)>0);
    CHECK(fwrite("a",1,1,f)==0 && ferror(f) && ftell(f)==10);
    CHECK(fputs("",f)<0 && fprintf(f,"%s","x")<0);
    rewind(f);
    CHECK(!ferror(f) && getc(f)==EOF && ferror(f) && ftell(f)==0);
    CHECK(fscanf(f,"%c",&one)==EOF && !fread(&one,1,1,f));
    char *line=NULL;
    size_t cap=0;
    CHECK(getline(&line,&cap,f)<0 && !line && ungetc('x',f)==EOF);
    clearerr(f);
    CHECK(fgetwc(f)==0xe9 && getwc(f)==0x4e2d && getwc(f)==0x1f30d && ftell(f)==9);
    CHECK(ungetwc(0x1f30d,f)==0x1f30d && ftell(f)==5);
    CHECK(!fseek(f,0,SEEK_CUR) && getwc(f)==0x1f30d && getwc(f)=='\n');
    CHECK(getwc(f)==WEOF && feof(f) && ungetwc(0,f)==0 && getwc(f)==0);
    CHECK(ungetwc('b',f)=='b' && ungetwc('a',f)=='a' && getwc(f)=='a' && getwc(f)=='b');
    CHECK(!fclose(f));
    f=fmemopen(&one,1,"w");
    CHECK(f && fwide(f,1)<0 && fputwc(0,f)==WEOF && !fclose(f));
    f=open_memstream(&line,&cap);
    CHECK(f && fwide(f,1)<0 && !fclose(f));
    free(line);
    f=tmpfile();
    CHECK(f && setlocale(LC_CTYPE,"C") && fwide(f,1)>0 && setlocale(LC_CTYPE,"C.UTF-8"));
    errno=0;
    CHECK(fputwc(0xe9,f)==WEOF && errno==EILSEQ && ferror(f) && ftell(f)==0);
    CHECK(!fclose(f));
    return 0;
}

static int splits(void) {
    static const char earth[]="\xf0\x9f\x8c\x8d";
    for (int cut=1;cut<4;cut++) {
        int p[2];
        CHECK(!pipe2(p,O_NONBLOCK));
        FILE *f=fdopen(p[0],"r");
        CHECK(f && write(p[1],earth,cut)==cut);
        errno=0;
        CHECK(getwc(f)==WEOF && errno==EAGAIN && ferror(f) && !feof(f));
        clearerr(f);
        CHECK(write(p[1],earth+cut,4-cut)==4-cut && getwc(f)==0x1f30d && !ferror(f));
        CHECK(write(p[1],earth,cut)==cut && !close(p[1]));
        errno=0;
        CHECK(getwc(f)==WEOF && errno==EILSEQ && ferror(f) && !feof(f));
        CHECK(!fclose(f));
    }
    FILE *f=tmpfile();
    // Seed the private state as it would be after the first two bytes.
    fpos_t prefix={0}, saved;
    prefix.__offset=2;
    CHECK(mbrtowc(NULL,earth,2,&prefix.__state)==(size_t)-2);
    CHECK(f && write(fileno(f),earth,4)==4 && fwide(f,1)>0);
    CHECK(!fsetpos(f,&prefix) && !fgetpos(f,&saved));
    CHECK(fgetwc(f)==0x1f30d && !fsetpos(f,&saved) && fgetwc(f)==0x1f30d);
    CHECK(!fsetpos(f,&saved) && !fseek(f,0,SEEK_SET) && getwc(f)==0x1f30d);
    CHECK(!fclose(f));
    f=tmpfile();
    CHECK(f && write(fileno(f),"\xed\xa0\x80",3)==3);
    rewind(f);
    errno=0;
    CHECK(fgetwc(f)==WEOF && errno==EILSEQ && ferror(f) && ftell(f)==2);
    CHECK(!fclose(f));
    return 0;
}
#endif

int main(void) {
    CHECK(setlocale(LC_ALL,"C.UTF-8"));
    CHECK(!positions() && !memory());
#ifdef NPKLIBC
    CHECK(!orientation() && !splits());
#endif
    return 0;
}
