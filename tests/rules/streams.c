/* Failure and hand-over rules of byte streams. */
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <wchar.h>
#include "check.h"

static void nothing(int s) { (void)s; }
static void alarm_in(int ms) {
    struct sigaction a = {.sa_handler = nothing};  /* no SA_RESTART */
    CHECK(!sigaction(SIGALRM, &a, 0));
    struct itimerspec t = {.it_value = {ms / 1000, ms % 1000 * 1000000L}, .it_interval = {0, 50000000}};
    static timer_t id;
    static int made;
    if (!made++) CHECK(!timer_create(CLOCK_MONOTONIC, 0, &id));
    CHECK(!timer_settime(id, 0, &t, 0));
}
static int finish(pid_t p) {
    int st;
    CHECK(waitpid(p, &st, 0) == p);
    return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
}

/* A handler without SA_RESTART ends a blocked transfer. */
static void interrupted(void) {
    int p[2];
    char b[16];
    CHECK(!pipe(p));
    FILE *f = fdopen(p[0], "r");
    alarm_in(30);
    errno = 0;
    CHECK(f && !fgets(b, 16, f) && errno == EINTR && ferror(f) && !feof(f));
    alarm_in(0);
    clearerr(f);
    CHECK(write(p[1], "later\n", 6) == 6 && fgets(b, 16, f) && !strcmp(b, "later\n"));
    CHECK(!fclose(f));
    CHECK(!close(p[1]) && !pipe(p));
    CHECK(fcntl(p[1], F_SETPIPE_SZ, 4096) == 4096);
    f = fdopen(p[1], "w");
    static char big[8192], own[8192];
    memset(big, 'z', sizeof big);
    CHECK(f && !setvbuf(f, own, _IOFBF, 8192) && fwrite(big, 1, 8000, f) == 8000);
    alarm_in(30);
    errno = 0;
    CHECK(fflush(f) == EOF && errno == EINTR);
    alarm_in(0);
#ifdef CHECK_NPK
    /* The part that was not written is still there. */
    size_t got = 0;
    ssize_t n;
    CHECK(!fcntl(p[0], F_SETFL, O_NONBLOCK));
    while (got < 8000) {
        while ((n = read(p[0], big, sizeof big)) > 0) got += n;
        if (got < 8000) CHECK(fcntl(p[1], F_SETFL, O_NONBLOCK) == 0 && (fflush(f) == 0 || errno == EAGAIN));
    }
    CHECK(got == 8000);
#endif
    close(p[0]);
    signal(SIGPIPE, SIG_IGN);
    fclose(f);
}

/* fwrite reports what it kept, so repeating the rest loses and doubles nothing. */
static void repeated(void) {
#ifndef CHECK_GLIBC  /* counts bytes it still holds */
    int p[2];
    CHECK(!pipe2(p, O_NONBLOCK));
    FILE *f = fdopen(p[1], "w");
    CHECK(f && !setvbuf(f, 0, _IOLBF, 512));
    static char seen[200000];
    size_t got = 0, want = 0;
    for (int i = 0; i < 12000; i++) {
        char line[16];
        int n = sprintf(line, "%05d\n", i), done = 0;
        while (done < n) {
            clearerr(f);
            size_t k = fwrite(line + done, 1, n - done, f);
            done += k;
            if (done < n) {
                CHECK(errno == EAGAIN);
                ssize_t r = read(p[0], seen + got, 3000);
                CHECK(r > 0);
                got += r;
            }
        }
        want += n;
    }
    CHECK(!fflush(f) || errno == EAGAIN);
    for (ssize_t r; (r = read(p[0], seen + got, sizeof seen - got)) > 0 || fflush(f);) got += r > 0 ? r : 0;
    CHECK(got == want);
    for (int i = 0; i < 12000; i++) CHECK(atoi(seen + 6 * i) == i);
    close(p[0]);
    fclose(f);
#endif
}

static void reopened(void) {
    /* No length to truncate on a pipe. */
    int p[2];
    char b[16] = "";
    CHECK(!pipe(p));
    pid_t c = fork();
    if (!c) {
        dup2(p[1], 1);
        _exit(!freopen(0, "wb", stdout) || puts("text") < 0 || fclose(stdout) ? 9 : 0);
    }
    CHECK(!finish(c) && read(p[0], b, 16) == 5 && !memcmp(b, "text\n", 5));
    close(p[0]), close(p[1]);
    /* The usual preparation of a daemon. */
    c = fork();
    if (!c) {
        close(0);
        FILE *f = freopen("/dev/null", "r", stdin);
        _exit(f != stdin || fileno(stdin) || getchar() != EOF || !feof(stdin));
    }
    CHECK(!finish(c));
}

static void *put(void *a) {
    fputs("x", stdout);
    return a;
}
static void released(void) {
    /* Undefined in C but common. The stream must not stay locked. */
    pid_t c = fork();
    if (!c) {
        pthread_t t;
        alarm(5);
        if (freopen("/nonexistent/x", "w", stdout)) _exit(9);
        _exit(pthread_create(&t, 0, put, 0) || pthread_join(t, 0));
    }
    CHECK(!finish(c));
}

/* The next user of a shared file continues where this program stopped. */
static void handed_over(void) {
    char n[] = "/tmp/npk-streams-XXXXXX";
    int fd = mkstemp(n);
    CHECK(fd >= 0 && !unlink(n) && write(fd, "l1\nl2\nl3\n", 9) == 9 && !lseek(fd, 0, SEEK_SET));
    pid_t c = fork();
    if (!c) {
        char b[9];
        dup2(fd, 0);
        if (!fgets(b, 9, stdin)) _exit(9);
        exit(0);
    }
    CHECK(!finish(c) && lseek(fd, 0, SEEK_CUR) == 3);
    close(fd);
    fd = mkostemp(strcpy(n, "/tmp/npk-streams-XXXXXX"), O_SYNC | O_APPEND);
    CHECK(fd >= 0 && !unlink(n) && (fcntl(fd, F_GETFL) & (O_SYNC | O_APPEND)) == (O_SYNC | O_APPEND));
    close(fd);
}

/* Unread input on a socket does not stop the reply. */
static void answered(void) {
    int s[2];
    char b[16] = "";
    CHECK(!socketpair(AF_UNIX, SOCK_STREAM, 0, s) && write(s[0], "ask\nmore\n", 9) == 9);
    FILE *f = fdopen(s[1], "r+");
    CHECK(f && fgets(b, 16, f) && !strcmp(b, "ask\n"));
    CHECK(!fflush(f));
#ifdef CHECK_NPK
    CHECK(fgets(b, 16, f) && !strcmp(b, "more\n"));
    CHECK(write(s[0], "again\nrest\n", 11) == 11 && fgets(b, 16, f) && !strcmp(b, "again\n"));
#endif
    CHECK(fputs("reply\n", f) >= 0);
#ifndef CHECK_GLIBC  /* fails with ESPIPE */
    CHECK(!fflush(f));
    CHECK(read(s[0], b, 16) == 6 && !memcmp(b, "reply\n", 6));
#endif
    close(s[0]);
    fclose(f);
}

/* Packet pipes show the boundary of every write. */
static int packets[2];
static int packet(const char *text) {
    char b[600];
    ssize_t n = read(packets[0], b, sizeof b);
    return n == (ssize_t)strlen(text) && !memcmp(b, text, n);
}
static void single(void) {
    CHECK(!pipe2(packets, O_DIRECT));
    FILE *f = fdopen(packets[1], "w");
    CHECK(f && !setvbuf(f, 0, _IONBF, 0));
    CHECK(fprintf(f, "%s: line %d: %5.2f %c\n", "file.c", 12, 3.14159, 'x') == 25);
    CHECK(packet("file.c: line 12:  3.14 x\n"));
    CHECK(dprintf(packets[1], "%s-%05d-%x\n", "dp", 42, 255) == 12);
    CHECK(packet("dp-00042-ff\n"));
    /* Nothing is held back between calls. */
    CHECK(fputs("abc", f) >= 0 && packet("abc"));
    CHECK(fputc('!', f) == '!' && packet("!"));
    int saved = dup(2);
    CHECK(saved >= 0 && dup2(packets[1], 2) == 2);
    errno = ENOENT;
    perror("label");
    int after = errno;
    (void)after;
    psignal(SIGTERM, "sig");
    dup2(saved, 2);
    close(saved);
#ifndef CHECK_GLIBC
    CHECK(after == ENOENT);
#endif
#ifndef CHECK_MUSL
    CHECK(packet("label: No such file or directory\n"));
    CHECK(packet("sig: Terminated\n"));
#endif
#ifndef CHECK_GLIBC
    CHECK(!fwide(stderr, 0));
#endif
    fclose(f);
    close(packets[0]);
}

/* A blocked reader owes no output. */
static void *reader(void *a) {
    getchar();
    return a;
}
static void leaving(void) {
#ifdef CHECK_NPK
    int p[2];
    CHECK(!pipe(p));
    pid_t c = fork();
    if (!c) {
        pthread_t t;
        alarm(5);
        dup2(p[0], 0);
        if (pthread_create(&t, 0, reader, 0)) _exit(9);
        nanosleep(&(struct timespec){0, 50000000}, 0);
        fflush(0);
        exit(3);
    }
    CHECK(finish(c) == 3);
    close(p[0]), close(p[1]);
#else
    (void)reader;
#endif
}

static void memory(void) {
    char *s = 0;
    size_t n = 0;
    FILE *f = open_memstream(&s, &n);
    CHECK(f);
    for (int i = 0; i < 5000; i++) CHECK(fputc('a' + i % 26, f) == 'a' + i % 26);
    CHECK(!fflush(f) && n == 5000 && !s[5000] && s[4999] == 'a' + 4999 % 26);
    CHECK(!fseek(f, 10, SEEK_SET) && fputc('#', f) == '#' && !fseek(f, 0, SEEK_END) && fputc('$', f) == '$');
    CHECK(!fclose(f) && s[10] == '#');
#ifndef CHECK_GLIBC  /* seeks to the end of its storage instead */
    CHECK(n == 5001 && s[5000] == '$' && !s[5001]);
#endif
    f = fmemopen(s, n, "r");
    for (size_t i = 0; i < n; i++) CHECK(fgetc(f) == (unsigned char)s[i]);
    CHECK(fgetc(f) == EOF && feof(f) && ungetc('u', f) == 'u' && fgetc(f) == 'u' && !fclose(f));
    free(s);
}

int main(void) {
    interrupted();
    repeated();
    reopened();
    released();
    handed_over();
    answered();
    single();
    leaving();
    memory();
    FINISH("streams");
}
