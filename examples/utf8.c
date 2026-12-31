/* Count individual Unicode scalars and their printable cell widths.
   The input can contain NULs and a character can span two reads. */
#define _XOPEN_SOURCE 700
#include <locale.h>
#include <stdio.h>
#include <wchar.h>
#include <wctype.h>

int main(void) {
    if (!setlocale(LC_CTYPE, "C.UTF-8")) return 1;
    mbstate_t state = {0};
    char buf[2048];
    size_t bytes = 0, scalars = 0, letters = 0, cells = 0, n;
    while ((n = fread(buf, 1, sizeof buf, stdin)) != 0) {
        bytes += n;
        for (size_t i = 0; i < n;) {
            wchar_t wc;
            size_t used = mbrtowc(&wc, buf+i, n-i, &state);
            if (used == (size_t)-2) break;
            if (used == (size_t)-1) {
                fputs("invalid UTF-8\n", stderr);
                return 1;
            }
            i += used ? used : 1;
            scalars++;
            if (iswalpha(wc)) letters++;
            int width = wcwidth(wc);
            if (width > 0) cells += width;
        }
    }
    if (ferror(stdin)) return 1;
    if (!mbsinit(&state)) {
        fputs("incomplete UTF-8\n", stderr);
        return 1;
    }
    if (printf("%zu bytes, %zu scalars, %zu letters, %zu cells\n",
               bytes, scalars, letters, cells) < 0) return 1;
    return fflush(stdout) != 0;
}
