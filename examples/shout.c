/* A tiny C program that needs no host headers or startup files. */
#include <ctype.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>

static int send_all(const char *s, size_t n)
{
    while (n) {
        ssize_t count = write(STDOUT_FILENO, s, n);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            return 1;
        s += count;
        n -= (size_t)count;
    }
    return 0;
}

int main(int argc, char **argv)
{
    for (int i = 1; i < argc; ++i) {
        char *s = argv[i];
        size_t n = strlen(s);
        for (size_t j = 0; j < n; ++j)
            s[j] = (char)toupper((unsigned char)s[j]);
        if ((i > 1 && send_all(" ", 1)) || send_all(s, n))
            return 1;
    }
    return send_all("\n", 1);
}
