#include <assert.h>
#include <stdlib.h>
#include <unistd.h>
static void mark(char c) { if (write(1, &c, 1) != 1) _Exit(100); }
static void a(void) { mark('A'); }
static void b(void) { mark('B'); }
static void c(void) { mark('C'); if (atexit(b)) _Exit(101); }
static void nested(void) { mark('R'); exit(42); }

int main(int argc, char **argv)
{
    if (argc != 2 || atexit(a) || at_quick_exit(b) || at_quick_exit(a)) return 1;
    switch (argv[1][0]) {
        case 'a': abort();
        case 'l':
            /* No fixed limit. The list grows past its static part twice. */
            for (int i = 1; i < 700; i++) if (atexit(i % 255 ? a : b)) return 7;
            for (int i = 2; i < 700; i++) if (at_quick_exit(b)) return 8;
            return 45;
        case 'L':
            for (int i = 2; i < 700; i++) if (at_quick_exit(i % 255 ? a : b)) return 8;
            quick_exit(46);
        case 'f': assert(argc == 0); return 5;
        case 'q': quick_exit(40);
        case 'i': _Exit(41);
        case 'r': if (atexit(nested)) return 2; exit(99);
        case 'e': if (atexit(b)) return 3; exit(43);
        case 'm': if (atexit(c)) return 4; return 44;
    }
    return 6;
}
