#ifndef _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>

#ifdef NPKLIBC_ERRNO_H
_Static_assert(EDEADLOCK == EDEADLK && EWOULDBLOCK == EAGAIN && ENOTSUP == EOPNOTSUPP, "aliases");
_Static_assert(EFSBADCRC == EBADMSG && EFSCORRUPTED == EUCLEAN, "filesystem aliases");
#endif

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
int main(void) {
    char s[64] = "untouched";
    errno = EDOM;
    CHECK(!strcmp(strerror(EINVAL), "Invalid argument"));
    CHECK(!strcmp(strerror(ENOENT), "No such file or directory"));
    CHECK(errno == EDOM);
#ifdef _GNU_SOURCE
    CHECK(!strcmp(strerror_r(EINVAL, s, sizeof s), "Invalid argument"));
    CHECK(!strcmp(s, "untouched"));
    CHECK(strerror_r(-7, s, sizeof s) == s && !strcmp(s, "Unknown error -7"));
    CHECK(strerror_r(10000, s, 5) == s && !strcmp(s, "Unkn"));
    CHECK(!strcmp(strerror(INT_MIN), "Unknown error -2147483648"));
    for (int i = 0; i <= 133; ++i) {
        char *msg = strerror(i);
        CHECK(*msg);
        if (i == 41 || i == 58) CHECK(!strncmp(msg, "Unknown error ", 14));
        else CHECK(strncmp(msg, "Unknown error ", 14));
    }
    CHECK(!strcmp(strerror(0), "Success"));
#else
    CHECK(!strerror_r(EINVAL, s, sizeof s) && !strcmp(s, "Invalid argument"));
    CHECK(strerror_r(EINVAL, s, 4) == ERANGE);
    CHECK(strerror_r(ENOENT, s, 0) == ERANGE);
#ifdef NPKLIBC_STRING_H
    CHECK(!strcmp(s, "Inv"));
    CHECK(strerror_r(999, s, sizeof s) == EINVAL && !strcmp(s, "Unknown error 999"));
    CHECK(strerror_r(-1, s, 1) == EINVAL && !s[0]);
    CHECK(errno == EDOM);
#endif
#endif
    errno = ENOENT;
    perror("input");
    errno = EINVAL;
    perror("");
    errno = ENOENT;
    perror(NULL);
#ifdef NPKLIBC_STDIO_H
    CHECK(errno == ENOENT);
    CHECK(!close(2));
    errno = EBUSY;
    perror("closed");
    CHECK(ferror(stderr) && errno == EBUSY);
#endif
    return 0;
}
