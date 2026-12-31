/* A fixed integer prefix, then a variable-length byte string. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "timer.h"

int main(void)
{
    static const size_t lengths[] = {0, 16, 64, 2047, 2048, 2049, 16384};
    char text[16385], buf[16416], copy[16385];
    for (size_t i = 0; i < sizeof lengths / sizeof lengths[0]; ++i) {
        size_t n = lengths[i], reps = 4194304 / (n + 32);
        memset(text, 'x', n);
        text[n] = 0;
        unsigned long row[4] = {n, reps, 0, 0};
        unsigned long start = now();
        for (size_t j = 0; j < reps; ++j) {
            int len = snprintf(buf, sizeof buf, "%d:%08x:%s", -123456, 0xcafeu, text);
            if (len != (int)n + 17) return 1;
        }
        row[2] = now() - start;
        if (memcmp(buf, "-123456:0000cafe:", 17) || strcmp(buf + 17, text)) return 2;
        int a = 0;
        unsigned b = 0;
        start = now();
        for (size_t j = 0; j < reps; ++j) {
            int fields = sscanf(buf, "%d:%x:%16384s", &a, &b, copy);
            if (fields != (n ? 3 : 2)) return 3;
        }
        row[3] = now() - start;
        if (a != -123456 || b != 0xcafeu || (n && strcmp(copy, text))) return 4;
        if (write(1, row, sizeof row) != sizeof row) return 5;
    }
    return 0;
}
