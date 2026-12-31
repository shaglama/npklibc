#include <errno.h>
#include <stdlib.h>
#include <limits.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

int main(void)
{
    char *end;
    const char *bad = " -+x";
    CHECK(strtol(bad, &end, 0) == 0 && end == bad);
    CHECK(strtol("  -0XfaZ", &end, 0) == -250 && *end == 'Z');
    CHECK(strtoul("0x!", &end, 16) == 0 && *end == 'x');
    CHECK(strtoull("-1", NULL, 10) == ULLONG_MAX);
    CHECK(strtoimax("-9223372036854775808", NULL, 10) == INTMAX_MIN);
    CHECK(strtoumax("18446744073709551615", NULL, 10) == UINTMAX_MAX);
    CHECK(atoi("-2147483648") == INT_MIN && atol(" +010") == 10 && atoll("99X") == 99);
    errno = EDOM;
    CHECK(strtol("9223372036854775807", NULL, 10) == LONG_MAX && errno == EDOM);
    CHECK(strtol("-9223372036854775809!", &end, 10) == LONG_MIN && *end == '!' && errno == ERANGE);
    errno = 0;
    CHECK(strtoumax("18446744073709551616000?", &end, 0) == UINTMAX_MAX && *end == '?' && errno == ERANGE);
    static const char *const inputs[] = {
        "11x", "0b01", "-0x1f", "+0779", "  aBc123", "z", "ZZZ", "10000000000000000",
        "18446744073709551615", "-18446744073709551615", "-9223372036854775808",
        "9223372036854775808", "ffffffffffffffff", "0001", "2147483648", "0x", "  -"
    };
    /* Include offsets and range errors. No-conversion errno varies by libc. */
    for (int b = 0; b <= 36; ++b) {
        if (b == 1) continue;
        for (size_t i = 0; i < sizeof inputs / sizeof inputs[0]; ++i) {
            const char *s = inputs[i];
            uint64_t row[6];
            errno = 0;
            row[0] = (uint64_t)strtoll(s, &end, b);
            row[1] = end - s;
            row[2] = errno == ERANGE;
            errno = 0;
            row[3] = strtoul(s, &end, b);
            row[4] = end - s;
            row[5] = errno == ERANGE;
            CHECK(write(1, row, sizeof row) == sizeof row);
        }
    }
    return 0;
}
