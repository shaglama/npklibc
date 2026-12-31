/* Sizes are wide elements, excluding the terminator. Each block is a
   line ending in LF. Exercise the same mix on all three static libraries. */
#define _GNU_SOURCE
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <wchar.h>
#include "timer.h"

static wchar_t src[8193], dst[8193];
static char bytes[4*8192+1];

int main(void) {
    if (!setlocale(LC_ALL,"C.UTF-8")) return 1;
    /* 512 wchar_t units occupy 2048 bytes on this target. Also keep
       the 2048-element boundary distinct from the byte boundary. */
    static const size_t sizes[]={16,256,511,512,513,2047,2048,2049,8192};
    static const wchar_t alphabet[]=L"Aé中🌍";
    for (size_t j=0;j<sizeof sizes/sizeof *sizes;j++) {
        int n=sizes[j], reps=131072/n;
        size_t row[9]={n,reps}, start;
        for (int i=0;i<n-1;i++) src[i]=alphabet[i%4];
        src[n-1]='\n';
        src[n]=0;
        FILE *f=tmpfile();
        if (!f || fwide(f,1)<=0) return 2;
        start=now();
        for (int i=0;i<reps;i++) if (fputws(src,f)<0) return 3;
        if (fflush(f)) return 4;
        row[2]=now()-start;
        rewind(f);
        start=now();
        for (int i=0;i<reps;i++) if (fgetws(dst,n+1,f)!=dst) return 5;
        row[3]=now()-start;
        if (wmemcmp(dst,src,n+1) || fgetwc(f)!=WEOF || !feof(f) || fclose(f)) return 6;
        start=now();
        for (int i=0;i<reps;i++) if (swprintf(dst,n+1,L"%ls",src)!=n) return 7;
        row[4]=now()-start;
        if (wmemcmp(dst,src,n+1)) return 8;
        start=now();
        for (int i=0;i<reps;i++) if (swscanf(src,L"%ls",dst)!=1) return 9;
        row[5]=now()-start;
        if (wmemcmp(dst,src,n-1) || dst[n-1]) return 10;
        int len=0;
        for (int i=0;i<n-1;i++) len+=1+i%4;
        start=now();
        for (int i=0;i<reps;i++) if (snprintf(bytes,sizeof bytes,"%ls",src)!=len+1) return 11;
        row[6]=now()-start;
        start=now();
        for (int i=0;i<reps;i++) if (swprintf(dst,n+1,L"%s",bytes)!=n) return 12;
        row[7]=now()-start;
        if (wmemcmp(dst,src,n+1)) return 13;
        wchar_t *results=NULL;
        size_t count=0;
        FILE *mem=open_wmemstream(&results,&count);
        if (!mem) return 14;
        start=now();
        for (int i=0;i<reps;i++) if (fputws(src,mem)<0) return 15;
        if (fflush(mem)) return 16;
        row[8]=now()-start;
        if (fclose(mem) || count!=(size_t)n*reps || wmemcmp(results+count-n,src,n+1)) return 17;
        free(results);
        if (write(1,row,sizeof row)!=sizeof row) return 18;
    }
    return 0;
}
