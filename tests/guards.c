/* Test-only Linux fixture. Protect pages on both sides of the data, even
   before npklibc has mprotect. Each input can end on the last readable byte. */
#define _POSIX_C_SOURCE 200809L
#include <string.h>

static char pages[5 * 4096] __attribute__((aligned(4096)));

static int protect(char *p)
{
    long result;
    __asm__ volatile ("syscall" : "=a"(result) : "a"(10L), "D"(p), "S"(4096L), "d"(0L)
                      : "rcx", "r11", "memory");
    return result != 0;
}

int main(void)
{
    if (protect(pages) || protect(pages + 8192) || protect(pages + 16384))
        return 1;
    for (size_t size = 1; size <= 4096; ++size) {
        char *src = pages + 8192 - size, *dst = pages + 16384 - size;
        memset(src, 'a', size);
        if (memchr(src, 'b', size) || strnlen(src, size) != size)
            return 2;
        if (strncpy(dst, src, size) != dst || strncmp(src, dst, size))
            return 3;
        src[size - 1] = 0;
        if (strlen(src) != size - 1 || strchr(src, 'b') || strrchr(src, 'b'))
            return 4;
        if (strcpy(dst, src) != dst || strcmp(src, dst))
            return 5;
        if (memcpy(dst, src, size) != dst || memcmp(dst, src, size))
            return 6;
        if (memmove(dst, src, size) != dst || memmove(src, dst, size) != src)
            return 7;
    }
    return 0;
}
