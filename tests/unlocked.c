/* POSIX stream ownership in a single-threaded program. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#define CHECK(e) do { if (!(e)) { fprintf(stderr, "unlocked line %d: %s\n", __LINE__, #e); return 1; } } while (0)

#ifdef NPKLIBC_STDIO_H
/* A nonzero owner accounts for the first hold. The counter records
   additional holds. The IR generator checks the header shape. */
static long depth(FILE *f) {
    long n,owner;
    memcpy(&n, (unsigned char *)f + 24*sizeof(long), sizeof n);
    memcpy(&owner, (unsigned char *)f + 26*sizeof(long), sizeof owner);
    return n + (owner != 0);
}
#define DEPTH(f,n) CHECK(depth(f) == (n))
#else
#define DEPTH(f,n) ((void)0)
#endif

int main(void) {
    FILE *f=tmpfile(), *g=tmpfile();
    CHECK(f && g);
    DEPTH(f,0);
    DEPTH(g,0);
    errno=EDOM;
    flockfile(f);
    CHECK(!ftrylockfile(f) && !ftrylockfile(g) && errno==EDOM);
    CHECK(fwide(f,0)==0 && fwide(g,0)==0);
    DEPTH(f,2);
    DEPTH(g,1);
    for (int i=0; i<8193; i++) CHECK(putc_unlocked(i,f)==(i&255));
    CHECK(fwide(f,0)<0 && putc('!',f)=='!');
    funlockfile(f);
    DEPTH(f,1);
    rewind(f);
    for (int i=0; i<8193; i++) CHECK(getc_unlocked(f)==(i&255));
    CHECK(getc_unlocked(f)=='!' && getc_unlocked(f)==EOF && feof(f));
    CHECK(ungetc(255,f)==255 && getc_unlocked(f)==255 && !feof(f));
    funlockfile(f);
    DEPTH(f,0);
    DEPTH(g,1);
    CHECK(fputwc('W',g)=='W');
#ifdef NPKLIBC_STDIO_H
    CHECK(freopen("/dev/null","r",g)==g && !fwide(g,0));
    DEPTH(g,1);
#endif
    funlockfile(g);
    DEPTH(g,0);
    CHECK(!fclose(f) && !fclose(g));
    CHECK(ftrylockfile(stdin)==0 && ftrylockfile(stdout)==0);
    DEPTH(stdout,1);
    for (int i=0; i<8448; i++) {
        int c=getchar_unlocked();
        CHECK(c==(i&255) && putchar_unlocked(c)==c);
    }
    CHECK(getchar_unlocked()==EOF);
    CHECK(feof(stdin) && !ferror(stdin) && !fflush(stdout));
    funlockfile(stdout);
    funlockfile(stdin);
    DEPTH(stdin,0);
    return 0;
}
