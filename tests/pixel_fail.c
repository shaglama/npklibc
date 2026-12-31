/* Inject a failure into one allocation of the actual demo, then account for
   its remaining live allocations before main can return to the kernel. */
#include <errno.h>
#include <stdlib.h>
static int live, remaining;

static void *tracked_malloc(size_t n)
{
    if (--remaining == 0) { errno = ENOMEM; return NULL; }
    void *p = malloc(n);
    if (p) ++live;
    return p;
}

static void *tracked_realloc(void *p, size_t n)
{
    /* The demo grows an existing nonempty input buffer. */
    if (!p || !n) _Exit(98);
    if (--remaining == 0) { errno = ENOMEM; return NULL; }
    return realloc(p, n);
}

static void tracked_free(void *p)
{
    if (p) --live;
    free(p);
}

#define malloc tracked_malloc
#define realloc tracked_realloc
#define free tracked_free
#define main convert_main
#include "../examples/pixels.c"
#undef main

int main(int argc, char **argv)
{
    if (argc < 3) return 97;
    remaining = atoi(argv[1]);
    int status = convert_main(argc - 1, argv + 1);
    if (live || remaining) return 99;
    return status;
}
