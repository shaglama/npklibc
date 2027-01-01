/* One UTF-32LE record for every input byte. All ones denotes EILSEQ.
   A successful decode must also encode back to the same byte. */
#include <iconv.h>
#include <stdio.h>
#include <stdint.h>
#include <errno.h>

int main(void)
{
    const char *names[]={"ASCII","ISO-8859-1","ISO-8859-2","ISO-8859-15","WINDOWS-1252","WINDOWS-1251","KOI8-R"};
    for (unsigned page=0;page<sizeof names/sizeof *names;page++) {
        iconv_t d=iconv_open("UTF-32LE",names[page]);
        iconv_t e=iconv_open(names[page],"UTF-32LE");
        if (d==(iconv_t)-1||e==(iconv_t)-1)return 1;
        for (unsigned i=0;i<256;i++) {
            uint32_t scalar=0;
            char byte=(char)i, back=0,*x=&byte,*y=(char *)&scalar;
            size_t n=1,m=4;
            if (iconv(d,&x,&n,&y,&m)==(size_t)-1) {
                if (n!=1||m!=4||errno!=EILSEQ||x!=&byte||y!=(char *)&scalar)return 2;
                scalar=0xffffffff;
            } else {
                if (n || m || x!=&byte+1 || y!=(char *)&scalar+4)return 3;
                x=(char *)&scalar; y=&back; n=4; m=1;
                if (iconv(e,&x,&n,&y,&m)||n||m||back!=byte)return 4;
            }
            if (fwrite(&scalar,1,4,stdout)!=4)return 5;
        }
        if (iconv_close(e)||iconv_close(d))return 6;
    }
    return 0;
}
