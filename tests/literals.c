#include <errno.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
int main(void) {
    char *end;
    CHECK(strtold("  -1.25e+2!",&end)==-125.0L && *end=='!');
    CHECK(strtold("0x1.8p+2L",&end)==6.0L && *end=='L');
    CHECK(strtold(".125e-",&end)==0.125L && *end=='e');
    CHECK(strtold("12.5",NULL)==12.5L);
    const char *bad=" -.";
    CHECK(strtold(bad,&end)==0.0L && end==bad);
    errno=0;
    CHECK(strtold("1e999999",&end)>1e4900L && errno==ERANGE && *end==0);
    errno=0;
    CHECK(strtold("1e-999999",&end)==0.0L && errno==ERANGE && *end==0);
    return 0;
}
