/* Compile the upstream implementation with its file helpers enabled. */
#define QOI_IMPLEMENTATION
#include <qoi.h>

int main(void)
{
    qoi_desc desc;
    void *pixels = qoi_read("input.qoi", &desc, 4);
    if (!pixels) return 2;
    desc.channels = 4;
    int n = qoi_write("output.qoi", pixels, &desc);
    size_t size = (size_t)desc.width * desc.height * 4;
    int ok = n > 0 && fwrite(pixels, 1, size, stdout) == size && !fflush(stdout);
    free(pixels);
    return ok ? 0 : 3;
}
