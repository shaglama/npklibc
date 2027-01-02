/* Shared by the rule tests. CHECK_NPK marks npklibc, CHECK_MUSL musl. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int check_count;
#define CHECK(x) do { \
    check_count++; \
    if (!(x)) { dprintf(2, "%s:%d: %s (errno %d)\n", __FILE__, __LINE__, #x, errno); _exit(1); } \
} while (0)
#define FINISH(name) do { printf(name " ok\n"); return 0; } while (0)
