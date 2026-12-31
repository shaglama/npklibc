#define _GNU_SOURCE
#include <errno.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdint.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

int main(int argc, char **argv)
{
    size_t page = getpagesize();
    CHECK(page == 4096);
    int flags = MAP_PRIVATE | MAP_ANONYMOUS;
    char *p = mmap(NULL, page + 1, PROT_READ | PROT_WRITE, flags, -1, 0);
    CHECK(p != MAP_FAILED && (uintptr_t)p % page == 0);
    p[page] = 1;
    CHECK(mprotect(p + page, page, PROT_NONE) == 0);
    if (argc == 2 && argv[1][0] == 'g') return *(volatile char *)(p + page);
    CHECK(munmap(p + 1, page) == -1 && errno == EINVAL);
    CHECK(munmap(p, page + 1) == 0);
    if (argc == 2) return *(volatile char *)p;
    CHECK(mmap(NULL, 0, PROT_READ, flags, -1, 0) == MAP_FAILED && errno == EINVAL);
    CHECK(mmap(NULL, page, PROT_READ, MAP_PRIVATE, -1, 3) == MAP_FAILED && errno == EINVAL);
    CHECK(mmap(NULL, SIZE_MAX, PROT_READ, flags, -1, 0) == MAP_FAILED && errno == ENOMEM);
    return 0;
}
