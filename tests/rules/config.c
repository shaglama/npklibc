/* System limits, path limits, configuration strings, date templates and
   POSIX time zone rules. */
#include "check.h"
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <time.h>

static long value(int name)
{
    errno = 0;
    long n = sysconf(name);
    CHECK(!errno);
    return n;
}

static void limits(void)
{
    /* Headers and run-time answers describe the same system. */
    CHECK(value(_SC_VERSION) == _POSIX_VERSION && value(_SC_2_VERSION) == _POSIX2_VERSION);
    CHECK(value(_SC_PAGESIZE) == 4096 && value(_SC_CLK_TCK) == 100);
    CHECK(value(_SC_IOV_MAX) == IOV_MAX && value(_SC_NGROUPS_MAX) == NGROUPS_MAX);
    CHECK(value(_SC_RE_DUP_MAX) == RE_DUP_MAX);
    CHECK(value(_SC_SEM_VALUE_MAX) == SEM_VALUE_MAX && value(_SC_THREAD_KEYS_MAX) == PTHREAD_KEYS_MAX);
    CHECK(value(_SC_RTSIG_MAX) >= _POSIX_RTSIG_MAX && value(_SC_NPROCESSORS_ONLN) >= 1);
    CHECK(value(_SC_ATEXIT_MAX) >= 32 || value(_SC_ATEXIT_MAX) == -1);
    CHECK(value(_SC_OPEN_MAX) >= _POSIX_OPEN_MAX && value(_SC_ARG_MAX) >= _POSIX_ARG_MAX);
    CHECK(value(_SC_TIMERS) == _POSIX_TIMERS && value(_SC_THREADS) == _POSIX_THREADS);
    CHECK(value(_SC_SPAWN) == _POSIX_SPAWN && value(_SC_MONOTONIC_CLOCK) >= 0);
#ifdef CHECK_NPK
    CHECK(value(_SC_RTSIG_MAX) == SIGRTMAX - SIGRTMIN + 1 && value(_SC_RTSIG_MAX) == RTSIG_MAX);
    CHECK(value(_SC_THREAD_STACK_MIN) == PTHREAD_STACK_MIN && value(_SC_LINE_MAX) == LINE_MAX);
    CHECK(value(_SC_PRIORITIZED_IO) == -1 && value(_SC_TYPED_MEMORY_OBJECTS) == -1);
    CHECK(value(_SC_MINSIGSTKSZ) <= SIGSTKSZ && value(_SC_MINSIGSTKSZ) < value(_SC_SIGSTKSZ));
#endif
    errno = 0;
    CHECK(sysconf(-1) == -1 && errno == EINVAL);
    errno = 0;
    CHECK(sysconf(9999) == -1 && errno == EINVAL);
}

static void paths(void)
{
    int p[2];
    CHECK(pathconf("/", _PC_NAME_MAX) == 255 && pathconf("/", _PC_PATH_MAX) == PATH_MAX);
    CHECK(!pipe(p) && fpathconf(p[1], _PC_PIPE_BUF) == PIPE_BUF);
    CHECK(pathconf("/", _PC_LINK_MAX) >= _POSIX_LINK_MAX && pathconf("/", _PC_NO_TRUNC) > 0);
    errno = 0;
    CHECK(pathconf("/", 9999) == -1 && errno == EINVAL);
#ifndef CHECK_MUSL  /* answers without looking at the file */
    errno = 0;
    CHECK(pathconf("/no/such/file", _PC_NAME_MAX) == -1 && errno == ENOENT);
#endif
    close(p[0]); close(p[1]);
    char text[256], cut[5];
    size_t n = confstr(_CS_PATH, text, sizeof text);
    CHECK(n > 4 && n == strlen(text) + 1 && strstr(text, "/bin"));
    CHECK(confstr(_CS_PATH, cut, 5) == n && strlen(cut) == 4 && !strncmp(cut, text, 4));
    CHECK(confstr(_CS_PATH, 0, 0) == n);
    errno = 0;
    CHECK(!confstr(9999, text, 1) && errno == EINVAL);
}

static void dates(void)
{
    char path[] = "/tmp/npk-datesXXXXXX";
    const char *templates = "%m\n%A %B %d, %Y, %H:%M:%S\n%A\n%B\n%m/%d/%y %I %p\n%d,%m,%Y %H:%M\n"
                            "at %A the %dst of %B in %Y\nrun job at %I %p,%B %dnd\n%b %a\n%b %a %Y\n%H:%M\n";
    unsetenv("DATEMSK");
    CHECK(!getdate("1") && getdate_err == 1);
    setenv("DATEMSK", "/no/such/file", 1);
    CHECK(!getdate("1") && (getdate_err == 2 || getdate_err == 3));
    setenv("DATEMSK", "/tmp", 1);
    CHECK(!getdate("1") && getdate_err == 4);
    int f = mkstemp(path);
    CHECK(f >= 0 && write(f, templates, strlen(templates)) == (ssize_t)strlen(templates) && !close(f));
    setenv("DATEMSK", path, 1);

    time_t now = time(0);
    struct tm today = *localtime(&now), *d;
    CHECK((d = getdate("Friday September 18, 1987, 10:30:30")));
    CHECK(d->tm_year == 87 && d->tm_mon == 8 && d->tm_mday == 18 && d->tm_wday == 5);
    CHECK(d->tm_hour == 10 && d->tm_min == 30 && d->tm_sec == 30);
    CHECK((d = getdate("10/1/87 4 PM")) && d->tm_hour == 16 && !d->tm_min && d->tm_mday == 1 && d->tm_mon == 9);
    CHECK((d = getdate("24,9,1986 10:30")) && d->tm_mday == 24 && d->tm_wday == 3);
    CHECK((d = getdate("at monday the 1st of december in 1986")) && d->tm_year == 86 && d->tm_mday == 1);
    /* A weekday alone means the next such day, today included. */
    CHECK((d = getdate("Friday")) && d->tm_wday == 5);
    struct tm copy = *d;
    double days = difftime(mktime(&copy), now) / 86400;
    CHECK(days > -0.1 && days < 7.1);
    /* A month alone starts on its first day, this year or next. */
    CHECK((d = getdate("January")) && !d->tm_mon && d->tm_year == today.tm_year + (today.tm_mon != 0));
    /* A month with a weekday means its first such day. */
    CHECK((d = getdate("Jan Wed 1989")) && d->tm_mday == 4 && d->tm_mon == 0 && d->tm_year == 89);
    CHECK((d = getdate("2/29/20 12 AM")) && d->tm_mday == 29 && !d->tm_hour);
    CHECK(!getdate("2/31/20 1 PM") && getdate_err == 8);
    CHECK(!getdate("xyz") && getdate_err == 7);
    CHECK(!getdate("Friday foo") && getdate_err == 7);
    CHECK(!unlink(path));
}

static void zone(const char *rule)
{
    CHECK(!setenv("TZ", rule, 1));
    tzset();
}

/* The offset changes exactly at this instant, and both sides convert back. */
static void change(time_t at, long before, long after, const char *names)
{
    char seen[32];
    for (int i = 0; i < 2; i++) {
        time_t t = at - !i;
        struct tm m;
        CHECK(localtime_r(&t, &m) && m.tm_gmtoff == (i ? after : before));
        strcpy(i ? seen + strlen(seen) : seen, m.tm_zone);
        if (!i) { strcat(seen, " "); }
        CHECK(mktime(&m) == t);
    }
    CHECK(!strcmp(seen, names));
}

static void zones(void)
{
    zone("EST5EDT,M3.2.0,M11.1.0");
    change(1583650800, -18000, -14400, "EST EDT");
    change(1604210400, -14400, -18000, "EDT EST");
    CHECK(timezone == 18000 && daylight && !strcmp(tzname[0], "EST") && !strcmp(tzname[1], "EDT"));
    zone("NZST-12NZDT,M9.5.0,M4.1.0/3");
    change(1586008800, 46800, 43200, "NZDT NZST");
    change(1601128800, 43200, 46800, "NZST NZDT");
    /* Quoted names, negative times and times beyond one day. */
    zone("<-03>3<-02>,M3.5.0/-2,M10.5.0/-1");
    change(1585443600, -10800, -7200, "-03 -02");
    change(1603587600, -7200, -10800, "-02 -03");
    zone("IST-2IDT,M3.4.4/26,M10.5.0");
    change(1585267200, 7200, 10800, "IST IDT");
    change(1603580400, 10800, 7200, "IDT IST");
    /* J60 is always March 1. Day 60 depends on the leap day. */
    zone("AAA5BBB,J60/0,J300/0");
    change(1583038800, -18000, -14400, "AAA BBB");
    change(1551416400, -18000, -14400, "AAA BBB");
    zone("AAA5BBB,60/0,300/0");
    change(1583038800, -18000, -14400, "AAA BBB");
    change(1551502800, -18000, -14400, "AAA BBB");
    /* Seconds in offsets, and daylight time below standard time. */
    zone("LMT0:36:30");
    struct tm m;
    time_t t = 0;
    CHECK(localtime_r(&t, &m) && m.tm_gmtoff == -2190 && m.tm_hour == 23 && m.tm_min == 23 && m.tm_sec == 30);
    CHECK(!daylight && timezone == 2190);
    zone("IST-1GMT0,M10.5.0,M3.5.0/1");
    change(1585443600, 0, 3600, "GMT IST");
    change(1603587600, 3600, 0, "IST GMT");
    zone("UTC0");
    CHECK(localtime_r(&t, &m) && !m.tm_gmtoff && !m.tm_hour && m.tm_year == 70);
}

int main(void)
{
    limits();
    paths();
    zone("UTC0");
#ifndef CHECK_MUSL  /* has no error for an unreadable template */
    dates();
#else
    (void)dates;
#endif
    zones();
    FINISH("config");
}
