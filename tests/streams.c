#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
static int positions(void)
{
    unsigned char src[32771], dst[32771];
    for (size_t i = 0; i < sizeof src; ++i) src[i] = (unsigned char)(i * 79);
    FILE *f = fopen("data", "w+bx");
    CHECK(f && !fopen("data", "wx") && errno == EEXIST);
    char backing[127];
    CHECK(!setvbuf(f, backing, _IOFBF, sizeof backing));
    CHECK(fwrite(src, 0, 100, f) == 0 && fwrite(src, 7, 3, f) == 3);
    CHECK(ftell(f) == 21);
    CHECK(fwrite(src + 21, 1, sizeof src - 21, f) == sizeof src - 21);
    CHECK(!fflush(f) && !fseek(f, 0, SEEK_SET));
    CHECK(fgetc(f) == 0 && getc(f) == 79 && ftell(f) == 2);
    fpos_t saved;
    CHECK(!fgetpos(f, &saved));
    CHECK(ungetc('X', f) == 'X' && ftell(f) == 1 && getc(f) == 'X');
    CHECK(!fseeko(f, -1, SEEK_CUR) && ftello(f) == 1 && fgetc(f) == 79);
    CHECK(!fsetpos(f, &saved) && fgetc(f) == src[2]);
    CHECK(!fflush(f) && lseek(fileno(f), 0, SEEK_CUR) == 3);
    rewind(f);
    CHECK(fread(dst, 1, sizeof dst, f) == sizeof dst && !memcmp(dst, src, sizeof src));
    CHECK(!feof(f) && fgetc(f) == EOF && feof(f) && !ferror(f));
    CHECK(ungetc(255, f) == 255 && !feof(f) && fgetc(f) == 255);
    CHECK(ungetc(EOF, f) == EOF);
    CHECK(!fseek(f, -5, SEEK_END));
    CHECK(fread(dst, 3, 2, f) == 1 && !memcmp(dst, src + sizeof src - 5, 3));
    CHECK(feof(f) && !ferror(f));
    clearerr(f);
    CHECK(!feof(f) && !ferror(f));
    CHECK(!fseek(f, 7, SEEK_SET) && fputc(511, f) == 255 && ftell(f) == 8);
    CHECK(!fseek(f, -1, SEEK_CUR) && fgetc(f) == 255);
    CHECK(!fseeko(f, 5L << 30, SEEK_SET) && ftello(f) == (5L << 30));
    CHECK(fputs("A", f) >= 0 && !fclose(f));
    f = fopen("data", "a+b");
    CHECK(f && !fseek(f, 1, SEEK_SET) && putc('B', f) == 'B');
    CHECK(!fflush(f) && ftell(f) == (5L << 30) + 2);
    CHECK(!fseek(f, -2, SEEK_END) && fgetc(f) == 'A' && getc(f) == 'B');
    CHECK(freopen("data", "w+", f) == f);
    CHECK(fputs("a\nbcd", f) >= 0 && !fseek(f, 0, SEEK_SET));
    char line[8];
    CHECK(fgets(line, 8, f) == line && !strcmp(line, "a\n"));
    CHECK(fgets(line, 3, f) == line && !strcmp(line, "bc"));
    CHECK(fgets(line, 8, f) == line && !strcmp(line, "d"));
    CHECK(!fgets(line, 8, f) && feof(f));
    CHECK(!fclose(f) && !unlink("data"));
    return 0;
}

static int pipes(void)
{
    int p[2];
    CHECK(!pipe(p));
    FILE *out = fdopen(p[1], "w");
    CHECK(out && fileno(out) == p[1]);
    CHECK(fputs("hi", out) >= 0 && !fflush(NULL));
    char b[4];
    CHECK(read(p[0], b, 2) == 2 && !memcmp(b, "hi", 2));
    CHECK(!fclose(out) && fcntl(p[1], F_GETFD) < 0 && errno == EBADF);
    FILE *in = fdopen(p[0], "r");
    CHECK(in && fseek(in, 0, SEEK_SET) != 0 && errno == ESPIPE);
    CHECK(fgetc(in) == EOF && feof(in) && !ferror(in));
    CHECK(!fclose(in));
    CHECK(!pipe2(p, O_NONBLOCK));
    in = fdopen(p[0], "r");
    CHECK(in && fgetc(in) == EOF && ferror(in) && !feof(in) && errno == EAGAIN);
    clearerr(in);
    CHECK(write(p[1], "q", 1) == 1 && getc(in) == 'q' && !ferror(in));
    CHECK(!fclose(in) && !close(p[1]));
    return 0;
}

int main(void)
{
    int rc = positions();
    if (rc) return rc;
    rc = pipes();
    if (rc) return rc;
    FILE *f = fopen("/dev/full", "w");
    CHECK(f && fputc('x', f) == 'x');
    CHECK(fflush(f) == EOF && errno == ENOSPC && ferror(f));
    clearerr(f);
    CHECK(!ferror(f));
    fclose(f);
    f = fopen("never", "z");
    CHECK(!f && errno == EINVAL);
    int file = open("file", O_CREAT | O_RDWR, 0600);
    CHECK(file >= 0 && write(file, "abc", 3) == 3 && lseek(file, 0, SEEK_SET) == 0);
    f = fdopen(file, "w");
    CHECK(f && !fclose(f));
    f = fopen("file", "r");
    CHECK(f && fgetc(f) == 'a');
    file = fileno(f);
    CHECK(!freopen("missing", "r", f) && errno == ENOENT);
    CHECK(fcntl(file, F_GETFD) == -1 && errno == EBADF);
    CHECK(!remove("file"));
    return 0;
}
