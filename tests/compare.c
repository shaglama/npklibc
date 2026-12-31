/* Exactly the same source is compiled with each library's headers. */
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)
static unsigned char report[32768];
static size_t used;

static void record(int value)
{
    if (used == sizeof report)
        _Exit(120);
    report[used++] = (unsigned char)value;
}

static int sign(int x) { return (x > 0) - (x < 0); }

static int characters(void)
{
    for (int c = -1; c <= 255; ++c) {
        /* Parentheses select the function even if the header defines a macro. */
        record(!!(isalnum)(c));
        record(!!(isalpha)(c));
        record(!!(isblank)(c));
        record(!!(iscntrl)(c));
        record(!!(isdigit)(c));
        record(!!(isgraph)(c));
        record(!!(islower)(c));
        record(!!(isprint)(c));
        record(!!(ispunct)(c));
        record(!!(isspace)(c));
        record(!!(isupper)(c));
        record(!!(isxdigit)(c));
        record((tolower)(c));
        record((toupper)(c));
    }
    CHECK((toupper)(-1) == -1 && (tolower)(-1) == -1);
    CHECK((isalpha)('a') && !(isalpha)(255) && (toupper)('z') == 'Z');
    return 0;
}

static int memory(void)
{
    unsigned char a[256], b[256];
    for (size_t j = 0; j < sizeof a; ++j)
        b[j] = (unsigned char)(j * 37 + 129);
    for (size_t n = 0; n <= 128; ++n) {
        for (size_t off = 0; off < 32; ++off) {
            /* An independent model checks every byte, including both canaries. */
            CHECK(memset(a, -2, sizeof a) == a);
            CHECK(memcpy(a + off, b + 31 - off, n) == a + off);
            for (size_t j = 0; j < sizeof a; ++j)
                CHECK(a[j] == (j >= off && j < off + n ? b[j - off + 31 - off] : 254));
            CHECK(memcmp(a + off, b + 31 - off, n) == 0);
            for (int dir = 0; dir < 2; ++dir) {
                size_t from = dir ? 32 : 32 + off;
                size_t to = dir ? 32 + off : 32;
                memcpy(a, b, sizeof a);
                CHECK(memmove(a + to, a + from, n) == a + to);
                for (size_t j = 0; j < sizeof a; ++j)
                    CHECK(a[j] == b[j >= to && j < to + n ? from + (j - to) : j]);
            }
        }
        record(sign(memcmp(b, b + 1, n)));
        for (int c = -2; c <= 258; c += 7) {
            unsigned char *p = memchr(b, c, n);
            record(p ? (int)(p - b) : -1);
        }
    }
    /* Check both sides of each unaligned fill and copy independently. */
    static const size_t spans[]={0,1,3,4,5,7,8,9,15,16,17,31,32,33,63,64,65,
                                 2047,2048,2049,4095,4096,4097,8193};
    unsigned char src[8256],dst[8256];
    for (size_t j=0;j<sizeof src;j++) src[j]=(unsigned char)(j*73+11);
    for (size_t k=0;k<sizeof spans/sizeof *spans;k++) {
        size_t n=spans[k];
        for (size_t off=1;off<=32;off++) {
            size_t from=33-off;
            int value=(int)(off*39)-511;
            for (size_t j=0;j<sizeof dst;j++) dst[j]=0x59;
            CHECK(memset(dst+off,value,n)==dst+off);
            for (size_t j=0;j<sizeof dst;j++)
                CHECK(dst[j]==(j>=off && j<off+n ? (unsigned char)value : 0x59));
            CHECK(memcpy(dst+off,src+from,n)==dst+off);
            for (size_t j=0;j<sizeof dst;j++)
                CHECK(dst[j]==(j>=off && j<off+n ? src[from+j-off] : 0x59));
            unsigned char *x=src+from, *y=dst+off;
            CHECK(memcmp(x,y,n)==0);
            /* A later byte says the opposite. The first mismatch wins. */
            for (size_t i=0;i<n;i++) {
                if (i==16 && n>64) i=n-16;
                unsigned char a0=x[i],a1=x[n-1];
                x[n-1]=0; y[n-1]=255;
                x[i]=255; y[i]=0;
                CHECK(memcmp(x,y,n)>0 && memcmp(y,x,n)<0);
                x[i]=y[i]=a0;
                x[n-1]=y[n-1]=a1;
            }
        }
    }
    CHECK(memcmp("\377", "\001", 1) > 0);
    CHECK(memchr(b, 385, sizeof b) == b);
    return 0;
}

static int strings(void)
{
    char src[4100], dst[4102];
    const size_t sizes[] = {0, 1, 2, 7, 8, 15, 16, 31, 32, 63, 64, 127,
                            255, 511, 1023, 2047, 2048, 2049, 4095, 4096, 4097};
    for (size_t k = 0; k < sizeof sizes / sizeof sizes[0]; ++k) {
        size_t n = sizes[k];
        for (size_t j = 0; j < n; ++j)
            src[j] = (char)(1 + (j * 17) % 251);
        src[n] = 0;
        CHECK(strlen(src) == n);
        CHECK(strnlen(src, n + 1) == n);
        CHECK(strnlen(src, n / 2) == n / 2);
        CHECK(strnlen(src, (size_t)-1) == n);
        CHECK(strchr(src, 0) == src + n && strrchr(src, 0) == src + n);
        CHECK(strchr(src, -1) == NULL && strrchr(src, -1) == NULL);
        CHECK(strcpy(dst, src) == dst);
        CHECK(strcmp(src, dst) == 0 && strncmp(src, dst, (size_t)-1) == 0);
        for (int c = 0; c < 256; c += 5) {
            const char *first = strchr(src, c), *last = strrchr(src, c);
            int f = first ? (int)(first - src) : 65535;
            int l = last ? (int)(last - src) : 65535;
            record(f); record(f >> 8); record(l); record(l >> 8);
        }
        for (size_t limit = n / 2; limit <= n + 2; limit += 1 + n / 2) {
            memset(dst, '!', sizeof dst);
            CHECK(strncpy(dst, src, limit) == dst);
            for (size_t j = 0; j < limit; ++j)
                CHECK(dst[j] == (j < n ? src[j] : 0));
            CHECK(dst[limit] == '!');
            CHECK(strncmp(dst, src, limit) == 0);
        }
    }
    CHECK(strcmp("\377", "a") > 0 && strncmp("ab", "ac", 1) == 0);
    CHECK(strncmp("a", "ab", 2) < 0 && strcmp("aa", "a") > 0);
    return 0;
}

int main(void)
{
    int result = characters();
    if (!result) result = memory();
    if (!result) result = strings();
    if (result) return result;
    size_t done = 0;
    while (done < used) {
        ssize_t n = write(1, report + done, used - done);
        CHECK(n > 0);
        done += (size_t)n;
    }
    return 0;
}
