/* Local timing of repeated records on an anonymous temporary file. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "timer.h"

int main(void)
{
    static const size_t lengths[] = {64, 2047, 2048, 2049, 4096, 16384};
    char record[16384], buf[16384];
    for (size_t i = 0; i < sizeof lengths / sizeof lengths[0]; ++i) {
        size_t n = lengths[i], reps = 2097152 / n;
        memset(record, 'x', n);
        record[n - 1] = '\n';
        unsigned long row[5] = {n, reps, 0, 0, 0};
        FILE *f = tmpfile();
        if (!f) return 1;
        unsigned long start = now();
        for (size_t j = 0; j < reps; ++j)
            if (fwrite(record, 1, n, f) != n) return 2;
        if (fflush(f)) return 3;
        row[2] = now() - start;
        rewind(f);
        start = now();
        for (size_t j = 0; j < reps; ++j)
            if (fread(buf, 1, n, f) != n || buf[n - 1] != '\n') return 4;
        row[3] = now() - start;
        if (memcmp(record, buf, n)) return 5;
        rewind(f);
        size_t cap = 0;
        char *line = NULL;
        start = now();
        for (size_t j = 0; j < reps; ++j)
            if (getline(&line, &cap, f) != (ssize_t)n || line[n] || line[n - 1] != '\n') return 6;
        row[4] = now() - start;
        if (memcmp(line, record, n) || fclose(f)) return 7;
        free(line);
        if (write(1, row, sizeof row) != sizeof row) return 8;
    }
    return 0;
}
