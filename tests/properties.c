/* Fixed records in scalar order, including unassigned and surrogate slots. */
#define _GNU_SOURCE
#include <locale.h>
#include <stdio.h>
#include <wchar.h>
#include <wctype.h>
int main(void) {
    static int rows[4096][4];
    if (!setlocale(LC_ALL,"C.UTF-8")) return 1;
    for (unsigned c=0;c<0x110000;c++) {
        int *p=rows[c%4096];
        int mask=0;
        if (iswalnum(c)) mask|=1<<0;
        if (iswalpha(c)) mask|=1<<1;
        if (iswblank(c)) mask|=1<<2;
        if (iswcntrl(c)) mask|=1<<3;
        if (iswdigit(c)) mask|=1<<4;
        if (iswgraph(c)) mask|=1<<5;
        if (iswlower(c)) mask|=1<<6;
        if (iswprint(c)) mask|=1<<7;
        if (iswpunct(c)) mask|=1<<8;
        if (iswspace(c)) mask|=1<<9;
        if (iswupper(c)) mask|=1<<10;
        if (iswxdigit(c)) mask|=1<<11;
        p[0]=mask;
        p[1]=wcwidth(c);
        p[2]=(int)towlower(c)-(int)c;
        p[3]=(int)towupper(c)-(int)c;
        if (c%4096==4095 && fwrite(rows,1,sizeof rows,stdout)!=sizeof rows) return 2;
    }
    return fflush(stdout)!=0;
}
