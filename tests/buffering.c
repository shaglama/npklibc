/* npklibc-specific recovery and ownership policies. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
static int retry(void)
{
    int p[2];
    CHECK(!pipe2(p, O_NONBLOCK));
    int n = fcntl(p[1], F_GETPIPE_SZ);
    CHECK(n >= 4096);
    FILE *f = fdopen(p[1], "w");
    char *data = malloc(n + 4096), *got = malloc(n + 4096);
    CHECK(data && got && f && !setvbuf(f, NULL, _IOFBF, n + 8192));
    memset(data, 'a', n);
    memset(data + n, 'b', 4096);
    CHECK(fwrite(data, n + 4096, 1, f) == 1);
    CHECK(fflush(f) == EOF && errno == EAGAIN && ferror(f));
    CHECK(read(p[0], got, n) == n);
    clearerr(f);
    CHECK(!fflush(f) && !ferror(f));
    CHECK(read(p[0], got + n, 4096) == 4096 && !memcmp(got, data, n + 4096));
    CHECK(!fclose(f) && !read(p[0], got, 1) && !close(p[0]));
    free(data);
    free(got);
    return 0;
}
static int line(void)
{
    int p[2];
    CHECK(!pipe2(p, O_NONBLOCK));
    CHECK(!fdopen(p[0], "w") && errno == EINVAL);
    CHECK(fcntl(p[0], F_GETFL) >= 0);
    FILE *out = fdopen(p[1], "we");
    CHECK(out && fcntl(p[1], F_GETFD) == FD_CLOEXEC);
    char buf[8], got[8];
    CHECK(!setvbuf(out, buf, _IOLBF, sizeof buf));
    CHECK(fputs("ab", out) >= 0 && read(p[0], got, 1) < 0 && errno == EAGAIN);
    CHECK(fputs("c\nd", out) >= 0 && read(p[0], got, 8) == 4 && !memcmp(got, "abc\n", 4));
    int input[2];
    CHECK(!pipe(input));
    FILE *in = fdopen(input[0], "r");
    CHECK(in && !setvbuf(in, NULL, _IOLBF, 64));
    CHECK(write(input[1], "x", 1) == 1 && getc(in) == 'x');
    CHECK(read(p[0], got, 8) == 1 && got[0] == 'd');
    CHECK(!fclose(in) && !close(input[1]));
    CHECK(!fclose(out));
    CHECK(!close(p[0]));
    return 0;
}
int main(void)
{
    int rc = retry();
    if (rc) return rc;
    rc = line();
    if (rc) return rc;
    FILE *f = fopen("/dev/full", "w");
    CHECK(f && fputs("defer", f) >= 0 && fclose(f) == EOF && errno == ENOSPC);
    f = fopen("/dev/full", "w");
    CHECK(f);
    setbuf(f, NULL);
    CHECK(fputc('x', f) == EOF && errno == ENOSPC && ferror(f));
    CHECK(!fclose(f));
    f = fopen("test", "we+");
    CHECK(f && fcntl(fileno(f), F_GETFD) == FD_CLOEXEC);
    CHECK(!fwrite("x", SIZE_MAX, 2, f) && ferror(f) && errno == EOVERFLOW);
    rewind(f);
    CHECK(!ferror(f) && !feof(f));
    CHECK(!setvbuf(f, NULL, _IOFBF, 8192));
    CHECK(!setvbuf(f, NULL, _IOFBF, 32768));
    CHECK(!fclose(f));
    CHECK(!fopen("test", "r++") && errno == EINVAL);
    CHECK(!fopen("test", "rw") && errno == EINVAL);
    for (int i = 0; i < 2048; i++) {
        f = fopen("test", "r");
        CHECK(f && fileno(f) == 3 && !fclose(f));
    }
    f = fopen("test", "w+");
    CHECK(f && fputs("abcdefgh", f) >= 0 && !fseek(f, 0, SEEK_SET));
    int shadow = dup(fileno(f));
    CHECK(shadow >= 0 && getc(f) == 'a' && !fclose(f));
    CHECK(lseek(shadow, 0, SEEK_CUR) == 1 && !close(shadow));
    f = fopen("test", "a+");
    CHECK(f && !fseek(f, 4, SEEK_SET) && freopen(NULL, "w+", f) == f);
    CHECK(ftell(f) == 0 && !(fcntl(fileno(f), F_GETFL) & O_APPEND) && !fclose(f));
    CHECK(!remove("test"));
    return 0;
}
