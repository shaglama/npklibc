#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <unistd.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

int main(void)
{
    char fixed[6] = "hello";
    FILE *f = fmemopen(fixed, 5, "w+");
    CHECK(f && fileno(f) == -1 && errno == EBADF);
    CHECK(fwrite("abcdef", 2, 3, f) == 2 && ferror(f) && errno == ENOSPC);
    CHECK(!memcmp(fixed, "abcde", 6));
    CHECK(!fclose(f));
    f = fmemopen(fixed, 5, "r");
    CHECK(f && getc(f) == 'a' && ungetc('!', f) == '!' && ftell(f) == 0);
    CHECK(!fseek(f, 1, SEEK_CUR) && getc(f) == 'b');
    CHECK(fseek(f, -3, SEEK_CUR) != 0 && errno == EINVAL && getc(f) == 'c');
    CHECK(!fclose(f));

    char *data = NULL;
    size_t len = 0;
    f = open_memstream(&data, &len);
    CHECK(f && fputs("prefix", f) >= 0 && !fflush(f) && len == 6);
    CHECK(!fseek(f, 32L << 20, SEEK_SET));
    CHECK(putc('x', f) == EOF && errno == ENOMEM && ferror(f));
    CHECK(!fclose(f) && len == 6 && !strcmp(data, "prefix"));
    free(data);

    f = tmpfile();
    CHECK(f && !ftruncate(fileno(f), 32L << 20));
    data = NULL;
    len = 0;
    CHECK(getline(&data, &len, f) == -1 && errno == ENOMEM && ferror(f));
    CHECK(data && len && !data[0]);
    free(data);
    CHECK(!fclose(f));
    return 0;
}
