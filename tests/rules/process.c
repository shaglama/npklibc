/* Signals by name, clocks, timers, identity, directory reads and spawning. */
#include "check.h"
#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <time.h>

static void nap(long microseconds)
{
    struct timespec t = {0, microseconds * 1000};
    nanosleep(&t, 0);
}

static int reap(pid_t pid)
{
    int status;
    CHECK(pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status));
    return WEXITSTATUS(status);
}

static void names(void)
{
#ifdef CHECK_NPK
    char name[SIG2STR_MAX];
    int back;
    for (int s = -1; s < 70; s++) {
        int known = s > 0 && s <= SIGRTMAX && (s < 32 || s >= SIGRTMIN);
        CHECK((sig2str(s, name) == 0) == known);
        if (known) { CHECK(strlen(name) < SIG2STR_MAX && !str2sig(name, &back) && back == s); }
    }
    CHECK(!sig2str(SIGKILL, name) && !strcmp(name, "KILL"));
    CHECK(!sig2str(SIGRTMIN, name) && !strcmp(name, "RTMIN"));
    CHECK(!sig2str(SIGRTMAX - 1, name) && !strcmp(name, "RTMAX-1"));
    CHECK(!str2sig("15", &back) && back == SIGTERM);
    CHECK(str2sig("SIGHUP", &back) == -1 && str2sig("", &back) == -1);
    CHECK(str2sig("RTMIN+40", &back) == -1 && str2sig("65", &back) == -1);
#endif
    /* psiginfo writes to stderr without changing errno or the stream mode. */
    int p[2], saved = dup(2);
    char text[256] = "";
    CHECK(!pipe(p) && dup2(p[1], 2) == 2);
    siginfo_t info = {0};
    info.si_signo = SIGTERM;
    psiginfo(&info, "tag");
    dup2(saved, 2);
    CHECK(read(p[0], text, 255) > 5 && !strncmp(text, "tag: ", 5) && strstr(text, "erminated"));
    close(p[0]); close(p[1]); close(saved);
}

static void clocks(void)
{
    clockid_t clock;
    struct timespec t, bad = {0, -1};
    CHECK(!clock_getcpuclockid(0, &clock) && !clock_gettime(clock, &t));
    CHECK(!clock_getcpuclockid(getpid(), &clock) && !clock_gettime(clock, &t));
    CHECK(clock_getcpuclockid(99999999, &clock) == ESRCH);
    CHECK(!pthread_getcpuclockid(pthread_self(), &clock) && !clock_gettime(clock, &t));
    CHECK(clock_settime(CLOCK_REALTIME, &bad) == -1 && (errno == EINVAL || errno == EPERM));
    CHECK(clock_settime(CLOCK_MONOTONIC, &t) == -1 && errno == EINVAL);
}

static sem_t fired;
static _Atomic int total;
static volatile sig_atomic_t caught;
static void expire(union sigval v) { total += v.sival_int; sem_post(&fired); }
static void on_timer(int s, siginfo_t *info, void *context)
{
    (void)s; (void)context;
    caught = info->si_code == SI_TIMER ? info->si_value.sival_int : -1;
}

static void timers(void)
{
    timer_t timer;
    struct sigevent event = {0};
    struct itimerspec every = {{0, 2000000}, {0, 2000000}}, once = {{0, 0}, {0, 1}}, now;
    sem_init(&fired, 0, 0);
    event.sigev_notify = SIGEV_THREAD;
    event.sigev_notify_function = expire;
    event.sigev_value.sival_int = 3;
    CHECK(!timer_create(CLOCK_MONOTONIC, &event, &timer) && !timer_settime(timer, 0, &every, 0));
    for (int i = 0; i < 5; i++) { while (sem_wait(&fired)) { CHECK(errno == EINTR); } }
    CHECK(!timer_gettime(timer, &now) && now.it_interval.tv_nsec == 2000000);
    CHECK(timer_getoverrun(timer) >= 0 && !timer_delete(timer) && total >= 15);
    /* Deleting a timer races with the callback it has just started. */
    for (int i = 0; i < 100; i++) {
        CHECK(!timer_create(CLOCK_REALTIME, &event, &timer));
        CHECK(!timer_settime(timer, 0, &once, 0) && !timer_delete(timer));
    }
    struct sigaction action = {0};
    action.sa_sigaction = on_timer;
    action.sa_flags = SA_SIGINFO;
    CHECK(!sigaction(SIGUSR1, &action, 0));
    event = (struct sigevent){0};
    event.sigev_notify = SIGEV_SIGNAL;
    event.sigev_signo = SIGUSR1;
    event.sigev_value.sival_int = 5;
    CHECK(!timer_create(CLOCK_REALTIME, &event, &timer) && !timer_settime(timer, 0, &once, 0));
    for (int i = 0; i < 2000 && !caught; i++) { nap(1000); }
    CHECK(caught == 5 && !timer_delete(timer));
#ifdef CHECK_NPK
    CHECK(timer_delete(timer) == -1 && errno == EINVAL);
#endif
    event.sigev_notify = 77;
    CHECK(timer_create(CLOCK_REALTIME, &event, &timer) == -1 && errno == EINVAL);
    /* No event means SIGALRM with the timer ID as its value. */
    CHECK(!timer_create(CLOCK_REALTIME, 0, &timer) && !timer_delete(timer));
}

static _Atomic int stop;
static void *idle(void *p) { while (!stop) { nap(500); } return p; }

/* Every thread must take part in an identity change, and no thread may be
   left behind when it is refused. */
static void identity(void)
{
    uid_t r, e, s;
    gid_t gr, ge, gs;
    pthread_t threads[8];
    CHECK(!getresuid(&r, &e, &s) && r == getuid() && e == geteuid());
    CHECK(!getresgid(&gr, &ge, &gs) && gr == getgid() && ge == getegid());
    for (int i = 0; i < 8; i++) { CHECK(!pthread_create(&threads[i], 0, idle, 0)); }
    for (int i = 0; i < 50; i++) {
        CHECK(!setresuid(-1, -1, -1) && !setresgid(-1, -1, -1));
        CHECK(!setreuid(-1, geteuid()) && !setregid(-1, getegid()));
        CHECK(!seteuid(geteuid()) && !setegid(getegid()));
    }
    if (r && e && s) {
        CHECK(setuid(0) == -1 && errno == EPERM);
        CHECK(setresuid(0, 0, 0) == -1 && errno == EPERM);
    }
    stop = 1;
    for (int i = 0; i < 8; i++) { CHECK(!pthread_join(threads[i], 0)); }
    CHECK(gethostid() == gethostid());
}

static void random_and_environment(void)
{
    unsigned char a[257], b[256];
    CHECK(!getentropy(a, 256) && !getentropy(b, 256) && memcmp(a, b, 256));
    CHECK(getentropy(a, 257) == -1 && (errno == EINVAL || errno == EIO));
    CHECK(!setenv("RULE", "value", 1) && !strcmp(secure_getenv("RULE"), "value"));
    CHECK(!unsetenv("RULE") && !secure_getenv("RULE"));
}

static void directories(void)
{
    DIR *d = opendir("/");
    struct dirent entry, *p;
    int count = 0, dots = 0;
    CHECK(d);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    while (!readdir_r(d, &entry, &p) && p) {
        CHECK(p == &entry);
        count++;
        dots += !strcmp(entry.d_name, ".") || !strcmp(entry.d_name, "..");
    }
#pragma GCC diagnostic pop
    CHECK(!p && count > 3 && dots == 2 && !closedir(d));
#ifdef CHECK_NPK
    _Alignas(struct dirent) char buffer[4096];
    int f = open("/", O_RDONLY | O_DIRECTORY), again = 0;
    ssize_t n;
    while ((n = posix_getdents(f, buffer, sizeof buffer, 0)) > 0) {
        for (ssize_t at = 0; at < n; at += ((struct posix_dent *)(buffer + at))->d_reclen) { again++; }
    }
    CHECK(!n && again == count);
    CHECK(posix_getdents(f, buffer, sizeof buffer, 1) == -1);
    close(f);
#endif
}

static int shell(const posix_spawnattr_t *a, const char *command)
{
    pid_t pid;
    char *args[] = {"sh", "-c", (char *)command, 0};
    CHECK(!posix_spawn(&pid, "/bin/sh", 0, a, args, environ));
    return reap(pid);
}

static void children(void)
{
    pid_t pid = _Fork();
    if (!pid) { _exit(getpid() != getppid() ? 7 : 1); }
    CHECK(reap(pid) == 7);

    int f = open("/bin/sh", O_RDONLY | O_CLOEXEC);
    char *args[] = {"sh", "-c", "exit 9", 0};
    pid = fork();
    if (!pid) { fexecve(f, args, environ); _exit(1); }
    CHECK(reap(pid) == 9 && !close(f));
    CHECK(fexecve(-1, args, environ) == -1 && (errno == EBADF || errno == EINVAL));

    posix_spawnattr_t a;
    struct sched_param zero = {0}, got = {.sched_priority = 5};
    short flags;
    int policy;
    CHECK(!posix_spawnattr_init(&a));
    CHECK(!posix_spawnattr_setflags(&a, POSIX_SPAWN_SETSCHEDULER | POSIX_SPAWN_SETSCHEDPARAM));
    CHECK(!posix_spawnattr_getflags(&a, &flags));
    CHECK(flags == (POSIX_SPAWN_SETSCHEDULER | POSIX_SPAWN_SETSCHEDPARAM));
#ifdef CHECK_NPK
    CHECK(!posix_spawnattr_setschedpolicy(&a, SCHED_BATCH) && !posix_spawnattr_setschedparam(&a, &zero));
    CHECK(!posix_spawnattr_getschedpolicy(&a, &policy) && policy == SCHED_BATCH);
    CHECK(!posix_spawnattr_getschedparam(&a, &got) && !got.sched_priority);
    CHECK(!shell(&a, "set -- $(sed 's/.*) //' /proc/$$/stat); shift 38; test $1 = 3"));
#endif
    (void)zero; (void)got; (void)policy;
    CHECK(!posix_spawnattr_setflags(&a, POSIX_SPAWN_SETSID));
    CHECK(!shell(&a, "set -- $(sed 's/.*) //' /proc/$$/stat); test $4 = $$"));
    CHECK(!posix_spawnattr_setflags(&a, 0));
    CHECK(shell(&a, "set -- $(sed 's/.*) //' /proc/$$/stat); test $4 = $$") == 1);
    CHECK(!posix_spawnattr_destroy(&a));
}

int main(void)
{
    alarm(60);
    names();
    clocks();
    timers();
    identity();
    random_and_environment();
    directories();
    children();
    FINISH("process");
}
