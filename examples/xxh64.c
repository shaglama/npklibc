/* Streaming XXH64 for files and pipes. Use -c with a 16-digit hexadecimal sum. */
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#define XXH_STATIC_LINKING_ONLY
#define XXH_IMPLEMENTATION
#define XXH_NO_XXH3
#include "xxhash.h"

int main(int argc, char **argv) {
    uint64_t expected = 0;
    int check = argc > 1 && !strcmp(argv[1], "-c");
    if (check) {
        int used = 0;
        if (argc < 3 || strlen(argv[2]) != 16 || strspn(argv[2], "0123456789abcdefABCDEF") != 16 ||
            sscanf(argv[2], "%16" SCNx64 "%n", &expected, &used) != 1 || used != 16) {
            fputs("expected 16 hexadecimal digits\n", stderr);
            return 2;
        }
        argv += 2;
        argc -= 2;
    }
    if (argc > 2) {
        fputs("usage: xxh64 [-c hex] [file|-]\n", stderr);
        return 2;
    }
    const char *name = argc == 2 ? argv[1] : "-";
    FILE *in = !strcmp(name, "-") ? stdin : fopen(name, "rb");
    if (!in) { perror(name); return 2; }
    XXH64_state_t state;
    XXH64_reset(&state, 0);
    unsigned char bytes[16384];
    size_t n;
    while ((n = fread(bytes, 1, sizeof bytes, in)) != 0)
        XXH64_update(&state, bytes, n);
    if (ferror(in)) { perror(name); return 2; }
    if (in != stdin && fclose(in)) { perror(name); return 2; }
    uint64_t sum = XXH64_digest(&state);
    if (check) {
        if (sum == expected) return 0;
        fprintf(stderr, "%s: expected %016" PRIx64 ", got %016" PRIx64 "\n", name, expected, sum);
        return 1;
    }
    if (printf("%016" PRIx64 "\n", sum) < 0 || fflush(stdout)) { perror("stdout"); return 2; }
    return 0;
}
