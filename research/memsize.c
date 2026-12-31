#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>

/* Return the length published by fclose after a backward edit and a
   seek back to the end. No output operation follows that final seek. */
int main(void)
{
    char *data = NULL;
    size_t n = 0;
    FILE *f = open_memstream(&data, &n);
    if (!f || fputs("abcdef", f) < 0 || fseek(f, 1, SEEK_SET) || fputc('B', f) == EOF ||
        fseek(f, 6, SEEK_SET) || ftell(f) != 6 || fclose(f)) return 99;
    free(data);
    return n <= 6 ? (int)n : 98;
}
