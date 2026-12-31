/* Exercise the syscall path even on kernels with a usable vDSO. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <time.h>
extern void *__npk_vdso;

int main(void) {
    struct timespec a, b;
    __npk_vdso = 0;
    errno = EDOM;
    if (clock_gettime(CLOCK_MONOTONIC, &a) || errno != EDOM) return 1;
    static unsigned long unexpected[8];
    __npk_vdso = unexpected;
    if (clock_gettime(CLOCK_MONOTONIC, &b) || b.tv_sec < a.tv_sec) return 2;
    if (clock_gettime(99999, &b) != -1 || errno != EINVAL) return 3;
    return 0;
}
