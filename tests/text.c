#define _GNU_SOURCE
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

static int environment(void)
{
    CHECK(getenv("PROBE") && !strcmp(getenv("PROBE"), "ok"));
    CHECK(!getenv("") && !getenv("PRO") && !getenv("NOT_PRESENT"));
    CHECK(!setenv("PROBE", "no", 0) && !strcmp(getenv("PROBE"), "ok"));
    char val[] = "word";
    CHECK(!setenv("A", val, 1));
    val[0] = 'b';
    CHECK(!strcmp(getenv("A"), "word"));
    CHECK(!setenv("A", getenv("A") + 1, 1) && !strcmp(getenv("A"), "ord"));
    CHECK(!setenv("EMPTY", "", 1) && !*getenv("EMPTY"));
    char alias[] = "A=other";
    CHECK(!putenv(alias));
    alias[2] = 'O';
    CHECK(!strcmp(getenv("A"), "Other"));
    CHECK(!unsetenv("A") && !getenv("A"));
    CHECK(!unsetenv("A") && !strcmp(getenv("PROBE"), "ok"));
    CHECK(setenv("BAD=NAME", "v", 1) == -1 && errno == EINVAL);
    CHECK(unsetenv("") == -1 && errno == EINVAL);
    CHECK(!clearenv() && !getenv("PROBE"));
    CHECK(!setenv("NEW", "val", 1) && !strcmp(getenv("NEW"), "val"));
    return 0;
}

static int search(void)
{
    char hay[12], needle[7];
    for (unsigned h = 1; h < 2048; h++) {
        unsigned n = 0;
        for (unsigned j = h; j > 1; j >>= 1) hay[n++] = 'a' + (j & 1);
        hay[n] = 0;
        for (unsigned m = 1; m < 64; m++) {
            unsigned k = 0;
            for (unsigned j = m; j > 1; j >>= 1) needle[k++] = 'a' + (j & 1);
            needle[k] = 0;
            char *want = NULL;
            for (unsigned j = 0; j + k <= n; j++)
                if (!memcmp(hay + j, needle, k)) { want = hay + j; break; }
            CHECK(strstr(hay, needle) == want);
        }
    }
    static char many[100001], repeated[50001];
    memset(many, 'a', 100000);
    memset(repeated, 'a', 50000);
    repeated[49999] = 'b';
    CHECK(!strstr(many, repeated));
    many[99999] = 'b';
    CHECK(strstr(many, repeated) == many + 50000);
    return 0;
}

int main(void)
{
    int rc = environment();
    if (rc) return rc;
    char *s = strdup("hello"), *t = strndup("world", 3);
    CHECK(s && t && !strcmp(s, "hello") && !strcmp(t, "wor"));
    free(s); free(t);
    char buf[40] = "A";
    CHECK(strcat(buf, "b") == buf && strncat(buf, "cde", 2) == buf && !strcmp(buf, "Abcd"));
    CHECK(strspn(buf, "bA") == 2 && strcspn(buf, "dc") == 2 && strpbrk(buf, "c") == buf + 2);
    CHECK(!strpbrk(buf, "") && strspn("\377b", "b\377") == 2);
    char a[] = " a,b,,c ", b[] = "d:e", *x, *y;
    CHECK(!strcmp(strtok_r(a, " ,", &x), "a"));
    CHECK(!strcmp(strtok_r(b, ":", &y), "d"));
    CHECK(!strcmp(strtok_r(NULL, ",", &x), "b"));
    CHECK(!strcmp(strtok_r(NULL, ":", &y), "e"));
    CHECK(!strcmp(strtok_r(NULL, " ,", &x), "c") && !strtok_r(NULL, " ,", &x));
    char tokens[] = ",first,last";
    CHECK(!strcmp(strtok(tokens, ","), "first") && !strcmp(strtok(NULL, ","), "last"));
    return search();
}
