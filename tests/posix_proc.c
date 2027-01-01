#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/times.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "fail %s:%d (errno=%d)\n", __FILE__, __LINE__, errno); return 1; } } while (0)

static volatile sig_atomic_t got_alrm;
static void on_alrm(int s) { (void)s; got_alrm = 1; }

struct wait_ctx {
    sigset_t set;
    int mode;
    int ready_fd;
};

static void *cancel_waiter(void *arg) {
    struct wait_ctx *ctx = arg;
    char b = 'R';
    if (write(ctx->ready_fd, &b, 1) != 1) return NULL;
    if (ctx->mode == 0) {
        int sig = 0;
        sigwait(&ctx->set, &sig);
    } else {
        struct timespec ts = {10, 0};
        siginfo_t si;
        sigtimedwait(&ctx->set, &si, &ts);
    }
    return (void *)1;
}

int main(void) {
    /* uname & gethostname */
    struct utsname u;
    memset(&u, 0, sizeof(u));
    CHECK(uname(&u) == 0);
    CHECK(strcmp(u.sysname, "Linux") == 0);
    CHECK(u.nodename[0] != 0 && u.release[0] != 0 && u.machine[0] != 0);
    char host[128];
    CHECK(gethostname(host, sizeof(host)) == 0);
    CHECK(strcmp(host, u.nodename) == 0);
#ifdef NPK
    char tiny[2] = {'X', 'Y'};
    if (strlen(u.nodename) >= 2) {
        errno = 0;
        CHECK(gethostname(tiny, 2) == -1 && errno == ENAMETOOLONG);
        CHECK(tiny[0] == u.nodename[0] && tiny[1] == '\0');
    }
#endif
    printf("sys=%s\n", u.sysname);

    /* times */
    struct tms t1, t2;
    clock_t c1 = times(&t1);
    CHECK(c1 != (clock_t)-1);
    CHECK(t1.tms_utime >= 0 && t1.tms_stime >= 0 && t1.tms_cutime >= 0 && t1.tms_cstime >= 0);

    /* vfork + wait4 + wait3 + waitid (WNOWAIT, WNOHANG, P_PID, P_PGID) */
    pid_t vp = vfork();
    CHECK(vp >= 0);
    if (vp == 0) _exit(42);
    int st = 0;
    struct rusage ru;
    memset(&ru, 0x55, sizeof(ru));
    CHECK(wait4(vp, &st, 0, &ru) == vp);
    CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 42);
    CHECK(ru.ru_utime.tv_usec >= 0 && ru.ru_utime.tv_usec < 1000000);
    printf("vfork=%d\n", WEXITSTATUS(st));

    pid_t p2 = fork();
    CHECK(p2 >= 0);
    if (p2 == 0) _exit(19);
    siginfo_t si;
    memset(&si, 0x55, sizeof(si));
    CHECK(waitid(P_PID, (id_t)p2, &si, WEXITED | WNOWAIT) == 0);
    CHECK(si.si_signo == SIGCHLD && si.si_pid == p2 && si.si_status == 19);
    /* Still reapable because of WNOWAIT */
    st = 0;
    CHECK(wait3(&st, 0, &ru) == p2);
    CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 19);
    printf("waitid_nowait=%d\n", WEXITSTATUS(st));

    /* WNOHANG with running child zeroes si_pid and si_signo */
    int hold[2];
    CHECK(pipe(hold) == 0);
    pid_t p3 = fork();
    CHECK(p3 >= 0);
    if (p3 == 0) {
        close(hold[1]);
        char c;
        if (read(hold[0], &c, 1) < 0) _exit(2);
        _exit(7);
    }
    close(hold[0]);
    memset(&si, 0x55, sizeof(si));
    CHECK(waitid(P_PID, (id_t)p3, &si, WEXITED | WNOHANG) == 0);
    CHECK(si.si_pid == 0 && si.si_signo == 0);
    CHECK(write(hold[1], "x", 1) == 1);
    close(hold[1]);
    CHECK(waitid(P_PID, (id_t)p3, &si, WEXITED) == 0);
    CHECK(si.si_pid == p3 && si.si_status == 7);
    printf("waitid_reaped=%d\n", si.si_status);

    clock_t c2 = times(&t2);
    CHECK(c2 != (clock_t)-1 && c2 >= c1);

    /* killpg */
    errno = 0;
    CHECK(killpg(-1, 0) == -1 && errno == EINVAL);
    int ready[2];
    CHECK(pipe(ready) == 0);
    pid_t pg = fork();
    CHECK(pg >= 0);
    if (pg == 0) {
        close(ready[0]);
        if (setpgid(0, 0) != 0) _exit(90);
        if (write(ready[1], "1", 1) != 1) _exit(91);
        close(ready[1]);
        pause();
        _exit(92);
    }
    close(ready[1]);
    char tok;
    CHECK(read(ready[0], &tok, 1) == 1);
    close(ready[0]);
    CHECK(killpg(pg, SIGTERM) == 0);
    CHECK(waitpid(pg, &st, 0) == pg && WIFSIGNALED(st) && WTERMSIG(st) == SIGTERM);
    printf("killpg=%d\n", WTERMSIG(st));

    /* siginterrupt: flag=1 interrupts blocking read with EINTR */
#ifdef __GLIBC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
    CHECK(siginterrupt(999, 1) == -1 && errno == EINVAL);
    struct sigaction sa, old_sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_alrm;
    sa.sa_flags = SA_RESTART;
    CHECK(sigaction(SIGALRM, &sa, &old_sa) == 0);
    CHECK(siginterrupt(SIGALRM, 1) == 0);
    struct sigaction cur;
    CHECK(sigaction(SIGALRM, NULL, &cur) == 0 && !(cur.sa_flags & SA_RESTART));
    int pfd[2];
    CHECK(pipe(pfd) == 0);
    pid_t kicker = fork();
    CHECK(kicker >= 0);
    if (kicker == 0) {
        struct timespec d = {0, 20000000};
        nanosleep(&d, NULL);
        kill(getppid(), SIGALRM);
        _exit(0);
    }
    got_alrm = 0;
    errno = 0;
    char dummy;
    CHECK(read(pfd[0], &dummy, 1) == -1 && errno == EINTR && got_alrm == 1);
    CHECK(waitpid(kicker, &st, 0) == kicker && st == 0);
    CHECK(siginterrupt(SIGALRM, 0) == 0);
#ifdef __GLIBC__
#pragma GCC diagnostic pop
#endif
    CHECK(sigaction(SIGALRM, NULL, &cur) == 0 && (cur.sa_flags & SA_RESTART));
    CHECK(sigaction(SIGALRM, &old_sa, NULL) == 0);
    close(pfd[0]); close(pfd[1]);
    printf("siginterrupt=ok\n");

    /* sigwait, sigwaitinfo, sigtimedwait + deferred cancellation */
    sigset_t wset, oldmask;
    sigemptyset(&wset);
    sigaddset(&wset, SIGUSR1);
    CHECK(pthread_sigmask(SIG_BLOCK, &wset, &oldmask) == 0);
    CHECK(raise(SIGUSR1) == 0);
    int caught = 0;
    errno = EXDEV;
    CHECK(sigwait(&wset, &caught) == 0 && caught == SIGUSR1 && errno == EXDEV);
    CHECK(raise(SIGUSR1) == 0);
    memset(&si, 0, sizeof(si));
    CHECK(sigwaitinfo(&wset, &si) == SIGUSR1 && si.si_signo == SIGUSR1);
    struct timespec short_ts = {0, 1000000};
    errno = 0;
    CHECK(sigtimedwait(&wset, &si, &short_ts) == -1 && errno == EAGAIN);

    for (int mode = 0; mode < 2; mode++) {
        int rpipe[2];
        CHECK(pipe(rpipe) == 0);
        struct wait_ctx ctx = {wset, mode, rpipe[1]};
        pthread_t th;
        CHECK(pthread_create(&th, NULL, cancel_waiter, &ctx) == 0);
        char c;
        CHECK(read(rpipe[0], &c, 1) == 1);
        close(rpipe[0]); close(rpipe[1]);
        struct timespec pause_ts = {0, 5000000};
        nanosleep(&pause_ts, NULL);
        CHECK(pthread_cancel(th) == 0);
        void *ret = NULL;
        CHECK(pthread_join(th, &ret) == 0 && ret == PTHREAD_CANCELED);
    }
    CHECK(pthread_sigmask(SIG_SETMASK, &oldmask, NULL) == 0);
    printf("sigwait=ok\n");

    /* getpriority, setpriority, nice (isolated in child so process niceness is unchanged) */
    pid_t np = fork();
    CHECK(np >= 0);
    if (np == 0) {
        errno = 0;
        int base = getpriority(PRIO_PROCESS, 0);
        if (errno != 0) _exit(10);
        errno = 0;
        int n1 = nice(3);
        if (errno != 0 || n1 != base + 3) _exit(11);
        errno = 0;
        if (getpriority(PRIO_PROCESS, 0) != base + 3 || errno != 0) _exit(12);
        if (setpriority(PRIO_PROCESS, 0, base + 5) != 0) _exit(13);
        errno = 0;
        if (getpriority(PRIO_PROCESS, 0) != base + 5 || errno != 0) _exit(14);
        if (geteuid() != 0) {
            errno = 0;
            if (setpriority(PRIO_PROCESS, 0, base) != -1 || errno != EACCES) _exit(15);
            errno = 0;
            if (nice(-5) != -1 || errno != EPERM) _exit(16);
        }
        _exit(0);
    }
    CHECK(waitpid(np, &st, 0) == np && WIFEXITED(st) && WEXITSTATUS(st) == 0);
    printf("priority=ok\n");

    /* ctermid, posix_openpt, grantpt, unlockpt, ptsname, ptsname_r, ttyname, ttyname_r, tcgetpgrp/tcsetpgrp/tcgetsid */
    char cbuf[L_ctermid];
    char *(*volatile call_ctermid)(char *) = ctermid;
    CHECK(strcmp(ctermid(NULL), "/dev/tty") == 0);
    /* Call through a volatile pointer so LLVM 20 InferFunctionAttrs's incorrect
       nocapture on LibFunc_ctermid cannot fold ctermid(cbuf) == cbuf to false (N39). */
    CHECK(call_ctermid(cbuf) == cbuf && strcmp(cbuf, "/dev/tty") == 0);

    int master = posix_openpt(O_RDWR | O_NOCTTY);
    CHECK(master >= 0);
    CHECK(grantpt(master) == 0 && unlockpt(master) == 0);
    char pty_small[4];
    CHECK(ptsname_r(master, pty_small, sizeof(pty_small)) == ERANGE);
    char pty_path[64];
    CHECK(ptsname_r(master, pty_path, sizeof(pty_path)) == 0);
    char *pn = ptsname(master);
    CHECK(pn != NULL && strcmp(pn, pty_path) == 0 && strncmp(pn, "/dev/pts/", 9) == 0);

    int slave = open(pty_path, O_RDWR | O_NOCTTY);
    CHECK(slave >= 0 && isatty(slave));
    CHECK(ttyname_r(slave, pty_small, sizeof(pty_small)) == ERANGE);
    char tty_path[64];
    errno = EXDEV;
    CHECK(ttyname_r(slave, tty_path, sizeof(tty_path)) == 0);
#ifdef NPK
    CHECK(errno == EXDEV);
#endif
    CHECK(strcmp(tty_path, pty_path) == 0);
    char *tn = ttyname(slave);
    CHECK(tn != NULL && strcmp(tn, pty_path) == 0);

    int p2fd[2];
    CHECK(pipe(p2fd) == 0);
    errno = EXDEV;
    CHECK(ttyname_r(p2fd[0], tty_path, sizeof(tty_path)) == ENOTTY);
#ifdef NPK
    CHECK(errno == EXDEV);
#endif
    CHECK(ttyname_r(-1, tty_path, sizeof(tty_path)) == EBADF);
    CHECK(ttyname(p2fd[0]) == NULL && errno == ENOTTY);
    CHECK(ptsname_r(p2fd[0], pty_path, sizeof(pty_path)) == ENOTTY);
    CHECK(ptsname_r(-1, pty_path, sizeof(pty_path)) == EBADF);
    CHECK(unlockpt(p2fd[0]) == -1 && (errno == EINVAL || errno == ENOTTY));
#ifndef MUSL
    CHECK(errno == EINVAL);
#endif
#ifdef NPK
    CHECK(grantpt(-1) == -1 && errno == EBADF);
    CHECK(grantpt(p2fd[0]) == -1 && errno == EINVAL);
#endif
    close(p2fd[0]); close(p2fd[1]);

    /* Child establishes controlling terminal on slave PTY and exercises tcgetsid/tcgetpgrp/tcsetpgrp */
    pid_t tp = fork();
    CHECK(tp >= 0);
    if (tp == 0) {
        close(master);
        pid_t sid = setsid();
        if (sid < 0) _exit(20);
        if (ioctl(slave, TIOCSCTTY, 0) != 0) _exit(21);
        if (tcgetsid(slave) != sid) _exit(22);
        if (tcgetpgrp(slave) != sid) _exit(23);
        if (tcsetpgrp(slave, sid) != 0) _exit(24);
        if (tcsetpgrp(slave, -1) != -1 || errno != EINVAL) _exit(25);
        _exit(0);
    }
    CHECK(waitpid(tp, &st, 0) == tp && WIFEXITED(st) && WEXITSTATUS(st) == 0);
    close(slave);
    close(master);
    printf("pty=ok\n");

    /* getlogin / getlogin_r: verify ERANGE when available, and npklibc LOGNAME fallback */
    char lbuf[128];
    int lrc = getlogin_r(lbuf, sizeof(lbuf));
    if (lrc == 0) {
        CHECK(lbuf[0] != 0);
        CHECK(getlogin_r(lbuf, 1) == ERANGE);
        char *lg = getlogin();
        CHECK(lg != NULL && strcmp(lg, lbuf) == 0);
    } else {
        CHECK(lrc == ENXIO || lrc == ENOENT || lrc == ENOTTY);
    }
    printf("login=ok\n");
    return 0;
}
