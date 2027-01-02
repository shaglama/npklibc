/* A strict C17 program. Names outside ISO C belong to it, and the test links
   its own function for every one of them. The library must call none of those. */
#include <locale.h>
#include <math.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <threads.h>
#include <time.h>
#include <wchar.h>

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

int getline(char *, int);  /* the classic one, from another file */
extern int own_calls;

static mtx_t lock;
static cnd_t ready;
static tss_t key;
static once_flag once = ONCE_FLAG_INIT;
static int ran, state;
static atomic_int destroyed;  /* the destructors run at the same time */
static volatile sig_atomic_t caught;

static void first(void) { ran++; }
static void drop(void *p) { destroyed += *(int *)p; }
static void handler(int signal) { caught = signal; }
static void leave(void) { puts("own names ok"); }
static int compare(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

static int worker(void *arg)
{
    static int one = 1;
    call_once(&once, first);
    CHECK(tss_set(key, &one) == thrd_success && tss_get(key) == &one);
    mtx_lock(&lock);
    while (!state) { cnd_wait(&ready, &lock); }
    mtx_unlock(&lock);
    thrd_sleep(&(struct timespec){.tv_nsec = 1000000}, NULL);
    thrd_yield();
    return *(int *)arg + 1;
}

static void threads(void)
{
    thrd_t t[3];
    int arg = 41, result;
    struct timespec now;
    CHECK(mtx_init(&lock, mtx_timed) == thrd_success && cnd_init(&ready) == thrd_success);
    CHECK(tss_create(&key, drop) == thrd_success);
    for (int i = 0; i < 3; i++) { CHECK(thrd_create(&t[i], worker, &arg) == thrd_success); }
    mtx_lock(&lock);
    state = 1;
    cnd_broadcast(&ready);
    timespec_get(&now, TIME_UTC);
    now.tv_sec++;
    mtx_unlock(&lock);
    CHECK(mtx_timedlock(&lock, &now) == thrd_success && mtx_unlock(&lock) == thrd_success);
    for (int i = 0; i < 3; i++) { CHECK(thrd_join(t[i], &result) == thrd_success && result == 42); }
    CHECK(ran == 1 && destroyed == 3);
    tss_delete(key);
    cnd_destroy(&ready);
    mtx_destroy(&lock);
}

static void files(void)
{
    char name[L_tmpnam], other[L_tmpnam], line[100];
    int a;
    double d;
    CHECK(tmpnam(name) && tmpnam(other) && strcmp(name, other));
    FILE *f = fopen(name, "w+");
    CHECK(f && fprintf(f, "%d %.3f %s\n", 12, 2.5, "text") == 14 && !fflush(f));
    rewind(f);
    CHECK(fscanf(f, "%d %lf %99s", &a, &d, line) == 3 && a == 12 && d == 2.5 && !strcmp(line, "text"));
    CHECK(!fseek(f, 3, SEEK_SET) && ftell(f) == 3 && fgets(line, sizeof line, f) && !strcmp(line, "2.500 text\n"));
    CHECK(fgetc(f) == EOF && feof(f) && freopen(name, "a", f) && fputs("more", f) >= 0 && !fclose(f));
    CHECK(!rename(name, other) && !fopen(name, "r") && !remove(other));
    f = tmpfile();
    CHECK(f && fwrite("abc", 1, 3, f) == 3 && !fclose(f));
}

static void text(void)
{
    char b[200];
    wchar_t w[20];
    time_t when = 86400;
    CHECK(setlocale(LC_ALL, "C.UTF-8") && MB_CUR_MAX > 1 && mbstowcs(w, "a\xc3\xa9", 20) == 2 && w[1] == 0xe9);
    CHECK(snprintf(b, sizeof b, "%ls|%La|%g|%5d|%zu", w, 1.5L, 1e300, -3, sizeof b) > 0 && strtod("0x1.8p1", NULL) == 3);
    CHECK(wcstol(L"77", NULL, 8) == 63 && swprintf(w, 20, L"%s", "z") == 1 && *w == L'z');
    CHECK(setlocale(LC_ALL, "") && localeconv() && strcoll("a", "b") < 0 && strerror(2) && strxfrm(b, "q", 9) == 1);
    CHECK(strftime(b, sizeof b, "%Y-%m-%d %Z", localtime(&when)) && !strncmp(b, "1970-01-02", 10));
    CHECK(mktime(gmtime(&when)) != (time_t)-1 && asctime(gmtime(&when)) && ctime(&when) && time(NULL) > when && clock() >= 0);
}

int main(void)
{
    int v[200];
    for (int i = 0; i < 200; i++) { v[i] = (i * 7919) % 200; }
    qsort(v, 200, sizeof *v, compare);
    for (int i = 0; i < 200; i++) { CHECK(v[i] == i && bsearch(&i, v, 200, sizeof *v, compare) == &v[i]); }
    void *p = malloc(10), *q = aligned_alloc(4096, 8192), *r = calloc(1000, 1000);
    CHECK(p && q && r && (p = realloc(p, 3000000)));
    free(p);
    free(q);
    free(r);
    CHECK(lgamma(-0.5) > 1.2 && tgamma(5) == 24 && nan("1") != nan("1"));
    CHECK(getenv("OWN") && !strcmp(getenv("OWN"), "yes") && system(NULL) && !system("exit 0"));
    CHECK(signal(SIGTERM, handler) == SIG_DFL && !raise(SIGTERM) && caught == SIGTERM);
    files();
    text();
    threads();
    CHECK(!own_calls && getline(NULL, 0) == 0 && own_calls == 1);
    atexit(leave);
    return 0;
}
