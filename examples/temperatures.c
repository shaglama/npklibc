/* Read a Celsius value and a UTF-8 place name per line.
   Keep the entire record in a fixed array of wide characters. */
#include <errno.h>
#include <locale.h>
#include <math.h>
#include <stdio.h>
#include <wchar.h>
#include <wctype.h>

int main(void) {
    if (!setlocale(LC_CTYPE, "C.UTF-8")) return 1;
    wchar_t line[128];
    size_t number = 0;
    for (;;) {
        size_t n = 0;
        wint_t c;
        while ((c = fgetwc(stdin)) != WEOF && c != '\n') {
            if (!c || n == 127) {
                fwprintf(stderr, L"invalid record on line %zu\n", number + 1);
                return 1;
            }
            line[n++] = (wchar_t)c;
        }
        if (ferror(stdin)) {
            fwprintf(stderr, L"input error on line %zu\n", number + 1);
            return 1;
        }
        if (c == WEOF && !n) break;
        number++;
        line[n] = 0;
        wchar_t *place;
        errno = 0;
        double value = wcstod(line, &place);
        if (errno == ERANGE || !isfinite(value) || place == line || !iswspace(*place)) {
            fwprintf(stderr, L"invalid temperature on line %zu\n", number);
            return 1;
        }
        while (iswspace(*place)) place++;
        if (!*place) {
            fwprintf(stderr, L"missing name on line %zu\n", number);
            return 1;
        }
        if (wprintf(L"%ls  %.1f °C\n", place, value) < 0) return 1;
    }
    return fflush(stdout) != 0;
}
