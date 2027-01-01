#include <unistd.h>
#include <stdlib.h>
static void mark(char c)
{
    if (write(1, &c, 1) != 1) _Exit(99);
}
