#include <stdlib.h>
#include <inttypes.h>
#include <string.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
struct item { unsigned char key, index, tag; };
static int active;

static int integer(const void *x, const void *y)
{
    int a = *(const int *)x, b = *(const int *)y;
    return (a > b) - (a < b);
}

static int compare(const void *x, const void *y)
{
    if (!active) {
        int a[] = {5, -9, 3};
        qsort(a, 3, sizeof(int), integer);
        if (a[0] != -9 || a[1] != 3 || a[2] != 5) _Exit(99);
        active = 1;
    }
    return ((const struct item *)x)->key - ((const struct item *)y)->key;
}

int main(void)
{
    CHECK(abs(-1) == 1 && labs(-123456789012L) == 123456789012L && llabs(-2) == 2);
    CHECK(imaxabs(-7) == 7);
    for (int n = -31; n <= 31; ++n) for (int d = -9; d <= 9; ++d) if (d) {
        div_t r = div(n, d);
        CHECK(r.quot == n / d && r.rem == n % d);
        long k = n * 12345678901L;
        ldiv_t lr = ldiv(k, d);
        lldiv_t ll = lldiv(k, d);
        imaxdiv_t im = imaxdiv(k, d);
        CHECK(lr.quot == k / d && lr.rem == k % d);
        CHECK(ll.quot == lr.quot && ll.rem == lr.rem && im.quot == lr.quot && im.rem == lr.rem);
    }
    int saved[64];
    srand(17);
    for (int i = 0; i < 64; i++) { saved[i] = rand(); CHECK(saved[i] >= 0 && saved[i] <= RAND_MAX); }
    srand(17);
    for (int i = 0; i < 64; i++) CHECK(rand() == saved[i]);
    CHECK(saved[0] != saved[1]);
    struct item a[251];
    for (int n = 0; n <= 251; ++n) {
        unsigned char seen[251] = {0};
        for (int i = 0; i < n; ++i)
            a[i] = (struct item){(unsigned char)((i * 53 + n) % 17), (unsigned char)i, (unsigned char)(i ^ 0xa5)};
        qsort(a, n, sizeof *a, compare);
        for (int i = 0; i < n; ++i) {
            if (i) CHECK(a[i - 1].key <= a[i].key);
            CHECK(a[i].index < n && !seen[a[i].index]++);
            CHECK(a[i].tag == (a[i].index ^ 0xa5));
            CHECK(a[i].key == (a[i].index * 53 + n) % 17);
        }
        for (int key = 0; key <= 17; ++key) {
            struct item test = {(unsigned char)key, 0, 0};
            struct item *found = bsearch(&test, a, n, sizeof *a, compare);
            int want = 0;
            for (int i = 0; i < n; ++i) if (a[i].key == key) want = 1;
            CHECK(!!found == want);
            if (want) CHECK(found >= a && found < a + n && found->key == key);
        }
    }
    CHECK(active);
    return 0;
}
