// A freestanding C++ program that uses the library through its C headers.
#include <assert.h>
#include <complex.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <regex.h>
#include <setjmp.h>
#include <signal.h>
#include <stdalign.h>
#include <stdbit.h>
#include <stdbool.h>
#include <stdckdint.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdnoreturn.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <threads.h>
#include <time.h>
#include <uchar.h>
#include <unistd.h>
#include <wchar.h>

#define CHECK(x) do { if (!(x)) { dprintf(2, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); _exit(1); } } while (0)

static_assert(sizeof(bool) == 1 && sizeof(wchar_t) == 4 && sizeof(char16_t) == 2 && sizeof(char32_t) == 4, "types");
static_assert(alignof(max_align_t) == 16, "alignment");

template <typename A, typename B> struct Same { static const bool value = false; };
template <typename A> struct Same<A, A> { static const bool value = true; };
static_assert(Same<decltype(L'a'), wchar_t>::value && Same<decltype(nullptr), nullptr_t>::value, "built-in types");
static_assert(Same<decltype(strlen("")), size_t>::value, "strlen");

// The storage of a program without the C++ library comes from malloc.
void *operator new(size_t size) { return malloc(size ? size : 1); }
void operator delete(void *p) noexcept { free(p); }
#if __cplusplus >= 201402L
void operator delete(void *p, size_t) noexcept { free(p); }
#endif

struct Counter {
    static int live;
    int value;
    explicit Counter(int v) : value(v) { live++; }
    ~Counter() { live--; }
};
int Counter::live;

struct Global {
    char text[16];
    Global() { snprintf(text, sizeof text, "%d", 42); }
    ~Global() { puts("C++ ok"); }
};
static Global global;

struct Lock {
    pthread_mutex_t &mutex;
    explicit Lock(pthread_mutex_t &m) : mutex(m) { CHECK(pthread_mutex_lock(&mutex) == 0); }
    ~Lock() { CHECK(pthread_mutex_unlock(&mutex) == 0); }
};
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t recursive = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
static pthread_rwlock_t rwlock = PTHREAD_RWLOCK_INITIALIZER;
static pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static const in6_addr loopback = IN6ADDR_LOOPBACK_INIT;
static long total;
static thread_local Counter mine(7);

extern "C" {
static void *add(void *arg)
{
    for (int i = 0; i < 1000; i++) {
        Lock lock(mutex);
        total += mine.value;
    }
    return arg;
}
static int down(const void *a, const void *b)
{
    int x = *static_cast<const int *>(a), y = *static_cast<const int *>(b);
    return (y > x) - (y < x);
}
static int c11_thread(void *arg) { return *static_cast<int *>(arg) + 1; }
static void caught(int) {}
static void start() { total = 0; }
}

// Clang gives an ordinary main a C++ name in freestanding mode.
extern "C" int main()
{
    CHECK(strcmp(global.text, "42") == 0);  // constructors ran before main
    const char *none = NULL;
    CHECK(!none && sizeof NULL == sizeof none);

    Counter *one = new Counter(3);
    CHECK(one->value == 3 && Counter::live == 1);
    delete one;
    CHECK(Counter::live == 0);

    CHECK(pthread_once(&once, start) == 0 && pthread_cond_signal(&cond) == 0);
    CHECK(pthread_mutex_lock(&recursive) == 0 && pthread_mutex_trylock(&recursive) == 0);
    CHECK(pthread_rwlock_rdlock(&rwlock) == 0 && pthread_rwlock_unlock(&rwlock) == 0);
    CHECK(IN6_IS_ADDR_LOOPBACK(&loopback) && !IN6_IS_ADDR_UNSPECIFIED(&loopback));
    pthread_t threads[4];
    for (pthread_t &t : threads) CHECK(pthread_create(&t, nullptr, add, &t) == 0);
    for (pthread_t &t : threads) {
        void *result;
        CHECK(pthread_join(t, &result) == 0 && result == &t);
    }
    CHECK(total == 28000 && Counter::live == 0);
    thrd_t other;
    int input = 41, output = 0;
    CHECK(thrd_create(&other, c11_thread, &input) == thrd_success && thrd_join(other, &output) == thrd_success && output == 42);

    int values[] = {3, 1, 2};
    qsort(values, 3, sizeof *values, down);
    CHECK(values[0] == 3 && values[2] == 1);
    char buffer[64];
    CHECK(snprintf(buffer, sizeof buffer, "%" PRIu64 " %.3f %ls", UINT64_MAX, sqrt(2.0), L"wide") == 31);
    CHECK(strcmp(buffer, "18446744073709551615 1.414 wide") == 0);
    CHECK(strtol("0x1f", nullptr, 0) == 31 && isdigit('7') && toupper('a') == 'A');
    errno = 0;
    CHECK(open("/nonexistent/file", O_RDONLY) == -1 && errno == ENOENT);

    int sum;
    CHECK(ckd_add(&sum, INT_MAX, 1) && !ckd_add(&sum, 20, 22) && sum == 42);
    CHECK(stdc_count_ones_ui(0xffU) == 8 && stdc_has_single_bit_ui(8));
    CHECK(isnan(NAN) && signbit(-0.0) && fpclassify(1.0) == FP_NORMAL && fmax(1.0, 2.0) == 2.0);

    jmp_buf jump;
    volatile int rounds = 0;
    if (setjmp(jump) < 3) {
        rounds = rounds + 1;
        longjmp(jump, rounds);
    }
    CHECK(rounds == 3);

    struct sigaction action = {}, old;
    action.sa_handler = caught;
    CHECK(sigemptyset(&action.sa_mask) == 0 && sigaction(SIGUSR1, &action, &old) == 0 && old.sa_handler == SIG_DFL);
    CHECK(raise(SIGUSR1) == 0);

    mbstate_t state = {};
    char32_t scalar;
    CHECK(setlocale(LC_ALL, "C.UTF-8") && mbrtoc32(&scalar, "\xe2\x82\xac", 3, &state) == 3 && scalar == U'\u20ac');
    regex_t pattern;
    CHECK(regcomp(&pattern, "^a+b$", REG_EXTENDED | REG_NOSUB) == 0 && regexec(&pattern, "aaab", 0, nullptr, 0) == 0);
    regfree(&pattern);
    assert(Counter::live == 0);
    return 0;
}
