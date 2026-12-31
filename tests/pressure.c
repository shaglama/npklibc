#define _GNU_SOURCE
#include <stdlib.h>
#include <string.h>
#include <errno.h>

/* The parent sets RLIMIT_AS. A copy of this value will not fit. */
int main(void)
{
    size_t n = 9UL << 20;
    char *large = malloc(n);
    if (!large) return 1;
    memset(large, 'a', n - 1);
    large[n - 1] = 0;
    if (setenv("PROBE", large, 1) != -1 || errno != ENOMEM) return 2;
    if (strcmp(getenv("PROBE"), "ok")) return 3;
    /* A borrowed name might live in the very entry we are removing.
       Use a dedicated mapping so a stale read reliably faults. */
    large[70000] = 'A';
    large[70001] = 0;
    if (setenv("A", large, 1) || setenv("AB", "next", 1)) return 5;
    if (unsetenv(getenv("A") + 70000) || getenv("A") || !getenv("AB")) return 6;
    free(large);
    if (setenv("PROBE", "again", 1) || strcmp(getenv("PROBE"), "again")) return 7;
    return 0;
}
