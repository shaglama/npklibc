/* Copy a file or pipe. Use "-" for stdin or stdout. Refuse to overwrite. */
#include <stdio.h>
#include <string.h>

static int transfer(FILE *in, FILE *out)
{
    unsigned char buf[16384];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, in)) != 0) {
        if (fwrite(buf, 1, n, out) != n) return 1;
    }
    return ferror(in) || ferror(out);
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    FILE *in = !strcmp(argv[1], "-") ? stdin : fopen(argv[1], "rb");
    if (!in) return 3;
    FILE *out = !strcmp(argv[2], "-") ? stdout : fopen(argv[2], "wbx");
    if (!out) { fclose(in); return 4; }
    int status = transfer(in, out);
    if (fclose(in)) status = 1;
    if (fclose(out)) status = 1;
    return status;
}
