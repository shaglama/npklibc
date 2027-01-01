/* Time stpcpy/mempcpy at 2,048 bytes, getopt_long option parsing and
   64-entry scandir with alphasort across three C libraries. */
#define _GNU_SOURCE
#include <dirent.h>
#include <fcntl.h>
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define NPK_BENCH_CLOCK_ID 3L
#define now cpu_now
#include "timer.h"
#undef now

int main(void)
{
    unsigned long times[4];
    char src[2049], dst[2049];
    memset(src, 'a', 2048);
    src[2048] = 0;

    unsigned long start = cpu_now();
    unsigned long acc = 0;
    for (int i = 0; i < 200000; i++) {
        char *end = stpcpy(dst, src);
        acc += (unsigned long)(end - dst);
    }
    times[0] = cpu_now() - start;
    if (acc != 200000UL * 2048UL || dst[2048] != 0) return 1;

    start = cpu_now();
    acc = 0;
    for (int i = 0; i < 200000; i++) {
        char *end = mempcpy(dst, src, 2048);
        acc += (unsigned long)(end - dst);
    }
    times[1] = cpu_now() - start;
    if (acc != 200000UL * 2048UL || memcmp(dst, src, 2048) != 0) return 2;

    static const struct option opts[] = {
        {"verbose", no_argument, NULL, 'v'},
        {"output", required_argument, NULL, 'o'},
        {"jobs", optional_argument, NULL, 'j'},
        {NULL, 0, NULL, 0}
    };
    char *orig[] = {"tool", "in.c", "--verbose", "--output=out.o", "-j4", "extra.c", NULL};
    char *av[7];
    start = cpu_now();
    acc = 0;
    for (int i = 0; i < 50000; i++) {
        memcpy(av, orig, sizeof(av));
        optind = 0;
        opterr = 0;
        int c;
        while ((c = getopt_long(6, av, "vo:j::", opts, NULL)) != -1)
            acc += (unsigned long)c;
        acc += (unsigned long)optind;
    }
    times[2] = cpu_now() - start;
    if (acc == 0) return 3;

    if (mkdir("dir", 0700) != 0) return 4;
    char name[32];
    for (int i = 0; i < 64; i++) {
        snprintf(name, sizeof(name), "dir/entry-%02d.txt", (i * 29) & 63);
        int fd = open(name, O_CREAT | O_WRONLY, 0600);
        if (fd < 0 || close(fd) != 0) return 5;
    }
    start = cpu_now();
    for (int i = 0; i < 2000; i++) {
        struct dirent **list = NULL;
        int n = scandir("dir", &list, NULL, alphasort);
        if (n != 66 || !list) return 6;
        for (int k = 0; k < n; k++) free(list[k]);
        free(list);
    }
    times[3] = cpu_now() - start;
    for (int i = 0; i < 64; i++) {
        snprintf(name, sizeof(name), "dir/entry-%02d.txt", i);
        if (unlink(name) != 0) return 7;
    }
    if (rmdir("dir") != 0) return 8;
    return write(1, times, sizeof times) != sizeof times;
}
