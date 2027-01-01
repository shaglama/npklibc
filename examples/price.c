/* A small PIC library. The client supplies the C library at link time. */
#include <string.h>
int price(const char *item)
{
    return !strcmp(item, "pencil") ? 50 : 325;
}
