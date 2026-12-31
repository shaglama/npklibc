#include <stdlib.h>
#include <inttypes.h>
#include <errno.h>
int main(void)
{
    char *end;
    long x = strtol("0b1011!", &end, 0);
#if __STDC_VERSION__ > 201710L
    if (x != 11 || *end != '!') return 1;
    if (strtoul("0B111", NULL, 2) != 7 || strtoumax("0b", &end, 0) || *end != 'b') return 2;
    if (strtoimax("-0b10", NULL, 2) != -2 || strtoll("0b10", NULL, 10)) return 3;
#else
    if (x != 0 || *end != 'b') return 4;
#endif
    if (strtol("1", &end, 1) || errno != EINVAL) return 5;
    return 0;
}
