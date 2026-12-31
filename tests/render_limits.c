#define _GNU_SOURCE
#include <stdio.h>
#include <limits.h>
#include <errno.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
int main(void) {
    char b[16];
    CHECK(snprintf(b, sizeof b, "%*d", INT_MAX, 1) == INT_MAX && !strcmp(b, "               "));
    errno = 0;
    CHECK(snprintf(NULL, 0, "%*dx", INT_MAX, 0) < 0 && errno == EOVERFLOW);
    CHECK(snprintf(b, sizeof b, "%*d", INT_MIN, 0) < 0 && errno == EOVERFLOW);
    CHECK(snprintf(b, sizeof b, "%.999999999999999999999d", 1) < 0 && errno == EOVERFLOW);
    CHECK(snprintf(b, sizeof b, "bad%Q") < 0 && errno == EINVAL && !strcmp(b, "bad"));
    CHECK(snprintf(b, sizeof b, "%.*f", INT_MAX-2, 1.25)==INT_MAX && !strcmp(b,"1.2500000000000"));
    CHECK(snprintf(NULL, 0, "%.*f", INT_MAX, 1.25)<0 && errno==EOVERFLOW);
    CHECK(snprintf(b, sizeof b, "%p", (void *)0) == 5 && !strcmp(b, "(nil)"));
    CHECK(snprintf(b, sizeof b, "%#b %#B", 5u, 3u) == 10 && !strcmp(b, "0b101 0B11"));
    char *str = mmap(NULL, 8192, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    CHECK(str != MAP_FAILED && !mprotect(str+4096, 4096, PROT_NONE));
    memcpy(str+4093, "cat", 3);
    CHECK(snprintf(b, sizeof b, "%.3s", str+4093) == 3 && !strcmp(b, "cat"));
    CHECK(!munmap(str, 8192));
    char *p = b;
    CHECK(asprintf(&p, "prefix%*d", 64000000, 0) < 0 && errno == ENOMEM && !p);
    int fds[2], seen = -1;
    CHECK(!pipe2(fds, O_NONBLOCK));
    CHECK(fcntl(fds[1], F_SETPIPE_SZ, 4096) == 4096);
    char data[8193];
    memset(data, 'W', 8192);
    data[8192] = 0;
    CHECK(dprintf(fds[1], "%s%n", data, &seen) < 0 && errno == EAGAIN && seen == -1);
    CHECK(read(fds[0], data, sizeof data) == 4096);
    FILE *f = fdopen(fds[0], "r");
    CHECK(f && fprintf(f, "%s", "x") < 0 && ferror(f) && errno == EBADF);
    CHECK(!fclose(f) && !close(fds[1]));

    /* Width must stop a pipe read even when more input could arrive. */
    CHECK(!pipe2(fds, O_NONBLOCK));
    f = fdopen(fds[0], "r");
    double x = 0;
    CHECK(f && write(fds[1], "1.25", 4) == 4);
    CHECK(fscanf(f, "%4lf", &x) == 1 && x == 1.25 && !ferror(f));
    errno = 0;
    CHECK(fscanf(f, "%lf", &x) == EOF && ferror(f) && errno == EAGAIN);
    clearerr(f);
    CHECK(write(fds[1], "1e+!", 4) == 4);
    CHECK(fscanf(f, "%lf", &x) == 0 && x == 1.25 && getc(f) == '!');
    CHECK(fprintf(f, "%.2f", x) < 0 && ferror(f) && errno == EBADF);
    CHECK(!fclose(f) && !close(fds[1]));
    return 0;
}
