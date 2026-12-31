#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

static int lines(void)
{
    FILE *f = tmpfile();
    struct stat s;
    CHECK(f && !fstat(fileno(f), &s) && S_ISREG(s.st_mode) && s.st_nlink == 0);
    static const int sizes[] = {0, 1, 2047, 2048, 2049, 4096, 8193, 131071};
    char *line = NULL;
    size_t cap = 0;
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        for (int j = 0; j < sizes[i]; j++) CHECK(putc(j % 3 ? 'x' : 0, f) != EOF);
        CHECK(putc('\n', f) == '\n');
    }
    CHECK(fwrite("one\0two", 1, 7, f) == 7);
    rewind(f);
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        int n = sizes[i];
        CHECK(getline(&line, &cap, f) == n + 1 && cap >= (size_t)n + 2);
        CHECK(line[n] == '\n' && !line[n + 1]);
        for (int j = 0; j < n; ++j) CHECK(line[j] == (j % 3 ? 'x' : 0));
    }
    CHECK(getdelim(&line, &cap, 0, f) == 4 && !memcmp(line, "one\0", 5));
    CHECK(getline(&line, &cap, f) == 3 && !strcmp(line, "two") && feof(f));
    CHECK(getline(&line, &cap, f) == -1 && !ferror(f));
    free(line);
    CHECK(!fclose(f));
    return 0;
}

static int fixed(void)
{
    char buf[18] = "ab", dst[20];
    buf[17] = '!';
    FILE *f = fmemopen(buf, 17, "a+");
    CHECK(f && ftell(f) == 2 && !fseek(f, 0, SEEK_SET));
    CHECK(fputs("cd", f) >= 0 && !fflush(f) && !strcmp(buf, "abcd"));
    CHECK(fseek(f, 18, SEEK_SET) != 0 && !fclose(f));
    f = fmemopen(buf, 17, "w+");
    CHECK(f && fwrite("A\0B", 1, 3, f) == 3 && !fflush(f));
    CHECK(!memcmp(buf, "A\0B", 4));
    rewind(f);
    CHECK(fread(dst, 1, 18, f) == 3 && !memcmp(dst, buf, 3) && feof(f));
    CHECK(!fclose(f) && buf[17] == '!');
    f = fmemopen(buf, 17, "r");
    CHECK(f && fread(dst, 1, 18, f) == 17 && !memcmp(dst, buf, 17));
    CHECK(!fclose(f));
    f = fmemopen(NULL, 32, "w+");
    CHECK(f && fputs("owned", f) >= 0);
    rewind(f);
    CHECK(fgets(dst, sizeof dst, f) && !strcmp(dst, "owned"));
    CHECK(!fclose(f));
    return 0;
}

int main(void)
{
    int rc = lines();
    if (rc) return rc;
    rc = fixed();
    if (rc) return rc;
    char *data = NULL;
    size_t len = 99;
    FILE *f = open_memstream(&data, &len);
    CHECK(f && !fflush(f) && !len && data && !data[0]);
    CHECK(fwrite("abc\0", 1, 4, f) == 4 && !fflush(f));
    CHECK(len == 4 && !memcmp(data, "abc\0", 5));
    CHECK(!fseek(f, 2048, SEEK_SET) && putc('z', f) == 'z');
    for (int i = 0; i < 100000; ++i) CHECK(putc('A' + i % 20, f) == 'A' + i % 20);
    long end = ftell(f);
    CHECK(end == 102049 && !fseek(f, 1, SEEK_SET) && putc('B', f) == 'B');
    CHECK(!fseek(f, end, SEEK_SET) && putc('!', f) == '!' && !fclose(f));
    CHECK(len == (size_t)end + 1 && data[end] == '!' && !data[len] && !memcmp(data, "aBc", 3) && data[2048] == 'z');
    for (int i = 3; i < 2048; ++i) CHECK(!data[i]);
    for (int i = 0; i < 100000; ++i) CHECK(data[2049 + i] == 'A' + i % 20);
    free(data);
    return 0;
}
