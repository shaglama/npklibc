#include <stdio.h>
#include <stdlib.h>
static void last(void) { if (puts("last") < 0) _Exit(5); }
int main(int argc, char **argv)
{
    if (argc != 2 || atexit(last)) return 1;
    if (getchar() != 255 || getc(stdin) != EOF || !feof(stdin)) return 2;
    if (putchar('A') != 'A' || putc('B', stdout) != 'B') return 3;
    if (fputs("!", stderr) < 0) return 4;
    if (argv[1][0] == 'q') quick_exit(22);
    if (argv[1][0] == 'i') _Exit(23);
    return 21;
}
