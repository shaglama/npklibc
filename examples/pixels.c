/* Pipe tightly packed RGBA bytes to "encode WIDTH HEIGHT", or QOI to "decode".
   This demo accepts images up to 2048 by 2048. No FILE or host headers. */
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define QOI_IMPLEMENTATION
#define QOI_NO_STDIO
#include <qoi.h>

enum { MAX_SIDE = 2048, MAX_INPUT = MAX_SIDE * MAX_SIDE * 5 + 22 };

static unsigned dimension(const char *s)
{
    char *end;
    unsigned long n = strtoul(s, &end, 10);
    return *end || n > MAX_SIDE || *s < '0' || *s > '9' ? 0 : (unsigned)n;
}

static int send_all(const unsigned char *p, size_t n)
{
    while (n) {
        ssize_t sent = write(1, p, n);
        if (sent < 0 && errno == EINTR) continue;
        if (sent <= 0) return 1;
        p += sent;
        n -= (size_t)sent;
    }
    return 0;
}

static int convert(unsigned char *input, size_t size, qoi_desc desc)
{
    void *output;
    int n;
    if (desc.width) {
        if (size != (size_t)desc.width * desc.height * 4) return 3;
        output = qoi_encode(input, &desc, &n);
    } else {
        /* Bound allocation before passing untrusted dimensions to the decoder. */
        if (size < 23 || input[4] || input[5] || input[8] || input[9] ||
            input[6] * 256 + input[7] > MAX_SIDE || input[10] * 256 + input[11] > MAX_SIDE)
            return 3;
        output = qoi_decode(input, (int)size, &desc, 4);
        n = (int)(desc.width * desc.height * 4);
    }
    if (!output) return errno == ENOMEM ? 4 : 3;
    int status = send_all(output, (size_t)n);
    free(output);
    return status;
}

int main(int argc, char **argv)
{
    qoi_desc desc = {0, 0, 4, QOI_SRGB};
    size_t capacity = 4096;
    if (argc == 4 && !strcmp(argv[1], "encode")) {
        desc.width = dimension(argv[2]);
        desc.height = dimension(argv[3]);
        if (!desc.width || !desc.height) return 2;
        capacity = (size_t)desc.width * desc.height * 4 + 1;
    } else if (argc != 2 || strcmp(argv[1], "decode")) {
        return 2;
    }
    unsigned char *input = malloc(capacity);
    if (!input) return 4;
    size_t used = 0;
    int status;
    for (;;) {
        if (used == capacity) {
            if (desc.width || used > MAX_INPUT) { status = 3; break; }
            capacity = capacity * 2 > MAX_INPUT ? MAX_INPUT + 1 : capacity * 2;
            unsigned char *larger = realloc(input, capacity);
            if (!larger) { status = 4; break; }
            input = larger;
        }
        ssize_t n = read(0, input + used, capacity - used);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) { status = 1; break; }
        if (!n) { status = convert(input, used, desc); break; }
        used += (size_t)n;
    }
    free(input);
    return status;
}
