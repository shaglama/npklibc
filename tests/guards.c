/* Test-only Linux fixture. Protect pages on both sides of the data, independently
   of the public mprotect implementation. Each input can end on the last readable byte. */
#define _POSIX_C_SOURCE 200809L
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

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
        if (strxfrm(NULL, src, 0) != size - 1 || strxfrm(dst, src, size) != size - 1 ||
            strcoll(src, dst) || strxfrm(dst+1, src, size-1) != size - 1)
            return 11;
    }
    /* Delimiters at every alignment and at the final readable byte.
       A second pass without the delimiter must stop at the same page. */
    char *line = NULL;
    size_t cap = 0;
    for (int sep = 0; sep <= 255; ++sep) {
        for (int offset = 0; offset < 8; ++offset) {
            size_t n = 65 + offset + (sep % 32);
            char *src = pages + 8192 - n;
            memset(src, sep ^ 1, n);
            size_t at = n - 1 - (sep % 32);
            src[at] = (char)sep;
            FILE *f = fmemopen(src, n, "r");
            if (!f || getdelim(&line, &cap, sep, f) != (ssize_t)(at + 1) ||
                memcmp(src, line, at + 1) || line[at + 1]) return 8;
            if (fclose(f)) return 10;
            src[at] = (char)(sep ^ 1);
            f = fmemopen(src, n, "r");
            if (!f || getdelim(&line, &cap, sep, f) != (ssize_t)n ||
                memcmp(src, line, n) || line[n] || !feof(f) || fclose(f)) return 9;
        }
    }
    free(line);
    return 0;
}
