/* posix_spawn, system, popen and exec. The child must see the right signal
   state and descriptors, and must leave the parent's memory alone. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
#define A10 "x","x","x","x","x","x","x","x","x","x"
#define A100 A10,A10,A10,A10,A10,A10,A10,A10,A10,A10
extern char **environ;
static char *program;
static pid_t self;
static int mark;

static int done(pid_t child, int code) {
    int s;
    return waitpid(child, &s, 0)==child && WIFEXITED(s) && WEXITSTATUS(s)==code;
}
static int handler_of(int sig, void (*want)(int)) {
    struct sigaction a;
    return !sigaction(sig, NULL, &a) && a.sa_handler==want;
}
/* Runs as the spawned program. */
static int state(void) {
    sigset_t m;
    CHECK(handler_of(SIGUSR1, SIG_DFL) && handler_of(SIGUSR2, SIG_IGN));
    CHECK(handler_of(SIGINT, SIG_DFL) && handler_of(SIGQUIT, SIG_IGN));
    CHECK(!sigprocmask(SIG_BLOCK, NULL, &m) && sigismember(&m, SIGWINCH) && !sigismember(&m, SIGUSR1));
    CHECK(!sigismember(&m, SIGCHLD) && !sigismember(&m, SIGTERM));
    return 42;
}
static void note(int sig) {
    (void)sig;
    if (getpid()!=self && write(mark, "x", 1)!=1) _exit(96);
}

/* The sender signals the process group of a session made for this test, so
   only processes started here can receive anything. */
static int group(void) {
    int fd[2];
    char b;
    CHECK(setsid()==getpid() && getpgrp()==getpid() && !pipe2(fd, O_CLOEXEC));
    self=getpid();
    mark=fd[1];
    struct sigaction a={.sa_handler=note, .sa_flags=SA_RESTART};
    CHECK(!sigaction(SIGUSR1, &a, NULL));
    pid_t sender=fork();
    CHECK(sender>=0);
    if (!sender) {
        struct timespec pause={0, 20000};
        signal(SIGUSR1, SIG_IGN);
        while (getppid()==self && getpgrp()==self) { kill(0, SIGUSR1); nanosleep(&pause, NULL); }
        _exit(0);
    }
    char *argv[]={"sh", "-c", ":", NULL};
    for (int i=0; i<60; i++) {
        pid_t child;
        CHECK(!posix_spawn(&child, "/bin/sh", NULL, NULL, argv, environ));
        CHECK(waitpid(child, NULL, 0)==child);
        CHECK(system(":")!=-1);
        FILE *f=popen(":", "r");
        CHECK(f && pclose(f)!=-1);
    }
    CHECK(!kill(sender, SIGKILL) && waitpid(sender, NULL, 0)==sender && !close(fd[1]));
    CHECK(read(fd[0], &b, 1)==0);
    return 0;
}

/* churn changes environ, so a launching thread must not read it. */
static void *launches(void *arg) {
    char *argv[]={"sh", "-c", "exit 3", NULL}, *fixed[]={"PATH=/bin:/usr/bin", NULL};
    for (long i=0; i<12; i++) {
        pid_t child;
        if (posix_spawnp(&child, "sh", NULL, NULL, argv, fixed) || !done(child, 3)) return (void *)(i+1);
        int s=system("exit 4");
        if (!WIFEXITED(s) || WEXITSTATUS(s)!=4) return (void *)(i+100);
#if defined NPK || defined __GLIBC__
        /* musl's popen can fail with EBADF while another thread is in pclose. */
        FILE *f=popen("echo line", "r");
        char b[16];
        if (!f || !fgets(b, sizeof b, f) || strcmp(b, "line\n") || pclose(f)) return (void *)(i+200);
#endif
    }
    return arg;
}
static void *churn(void *arg) {
    volatile int *stop=arg;
    while (!*stop) {
#ifdef NPK
        /* Other libraries do not guard environ against a launch. */
        if (setenv("CHURN", "a long enough value to move the storage", 1) || unsetenv("CHURN")) return arg;
#endif
        void *p=malloc(4000);
        FILE *f=fopen("/dev/null", "r");
        if (!p || !f || fclose(f)) return arg;
        free(p);
    }
    return NULL;
}
static int threads(void) {
    pthread_t t[3], c;
    void *r;
    volatile int stop=0;
    CHECK(!pthread_create(&c, NULL, churn, (void *)&stop));
    for (int i=0; i<3; i++) CHECK(!pthread_create(t+i, NULL, launches, NULL));
    for (int i=0; i<3; i++) CHECK(!pthread_join(t[i], &r) && !r);
    stop=1;
    CHECK(!pthread_join(c, &r) && !r);
    return 0;
}

static int exec_calls(void) {
    pid_t child=fork();
    CHECK(child>=0);
    if (!child) {
        execl("/bin/sh", "sh", "-c", "test $# = 200 && exit 17", "sh", A100, A100, (char *)0);
        _exit(90);
    }
    CHECK(done(child, 17));
    /* execl is async-signal-safe, so it cannot depend on the heap. */
    child=fork();
    CHECK(child>=0);
    if (!child) {
        struct rlimit r={64<<20, 64<<20};
        if (setrlimit(RLIMIT_AS, &r)) _exit(91);
        /* A compiler may drop an allocation whose result is unused. */
        void *volatile kept;
        for (size_t n=1<<20; n>8; n/=2) while ((kept=malloc(n))) {}
        execl("/bin/sh", "sh", "-c", "exit 18", (char *)0);
        _exit(92);
    }
    CHECK(done(child, 18));
    int fd=open("script", O_CREAT|O_WRONLY, 0700);
    CHECK(fd>=0 && write(fd, "exit $1\n", 8)==8 && !close(fd));
    char *argv[]={"script", "19", NULL};
#if defined NPK || defined __GLIBC__
    for (int i=0; i<2; i++) {
        child=fork();
        CHECK(child>=0);
        if (!child) {
            if (setenv("PATH", "/none:.:/bin", 1)) _exit(93);
            if (i) execvp("./script", argv);
            execlp("script", "script", "19", (char *)0);
            _exit(94);
        }
        CHECK(done(child, 19));
    }
#endif
    CHECK(posix_spawn(&child, "./script", NULL, NULL, argv, environ)==ENOEXEC);
    CHECK(!unlink("script"));
    return 0;
}

static int actions(void) {
    posix_spawn_file_actions_t a;
    pid_t child;
    char *argv[]={"sh", "-c", "exit 7", NULL};
    int s;
    CHECK(!posix_spawn(NULL, "/bin/sh", NULL, NULL, argv, environ));
    CHECK(wait(&s)>0 && WIFEXITED(s) && WEXITSTATUS(s)==7);
    CHECK(!posix_spawn_file_actions_init(&a));
    for (int fd=-4; fd<0; fd++) {
        CHECK(posix_spawn_file_actions_addclose(&a, fd)==EBADF);
        CHECK(posix_spawn_file_actions_adddup2(&a, fd, 1)==EBADF && posix_spawn_file_actions_adddup2(&a, 1, fd)==EBADF);
        CHECK(posix_spawn_file_actions_addopen(&a, fd, "/", O_RDONLY, 0)==EBADF);
    }
    /* None of the rejected actions may run. */
    CHECK(!posix_spawn(&child, "/bin/sh", &a, NULL, argv, environ) && done(child, 7));
    CHECK(!posix_spawn_file_actions_adddup2(&a, 900, 1));
    errno=EDOM;
    CHECK(posix_spawn(&child, "/bin/sh", &a, NULL, argv, environ)==EBADF);
    CHECK(!posix_spawn_file_actions_destroy(&a));
    CHECK(posix_spawn(&child, "/", NULL, NULL, argv, environ)==EACCES);
    CHECK(posix_spawnp(&child, "no-npk-program", NULL, NULL, argv, environ)==ENOENT);
#ifdef NPK
    CHECK(errno==EDOM);
#endif
    CHECK(wait(&s)==-1 && errno==ECHILD);
    return 0;
}

static int streams(void) {
    /* The later child must not hold the first stream open. */
    FILE *w=popen("cat >held", "w"), *f=popen("read x; exit 5", "w");
    CHECK(w && f && fputs("text", w)>=0 && !pclose(w));
    CHECK(pclose(f)==5<<8 && !unlink("held"));
    f=popen(":", "re");
    CHECK(f && fcntl(fileno(f), F_GETFD)==FD_CLOEXEC && !pclose(f));
    f=popen(":", "r");
    CHECK(f && !fcntl(fileno(f), F_GETFD) && !pclose(f));
    /* A pipe end that already has the right number. */
    pid_t child=fork();
    CHECK(child>=0);
    if (!child) {
        char b[8]={0};
        close(0);
        close(1);
        f=popen("echo up", "r");
        _exit(f && fgets(b, 8, f) && !strcmp(b, "up\n") && !pclose(f) ? 20 : 95);
    }
    CHECK(done(child, 20));
#ifdef NPK
    CHECK(system("-npk 2>/dev/null; exit 5")==5<<8);
    f=popen("-npk 2>/dev/null; exit 6", "r");
    CHECK(f && pclose(f)==6<<8);
#endif
    return 0;
}

#ifdef NPK
static void *waits(void *arg) {
    *(int *)arg=system("while test ! -e go; do :; done; exit 9");
    return NULL;
}
/* system ignores SIGINT meanwhile. That must not reach another child. */
static int overlap(char **argv) {
    pthread_t t;
    pid_t child;
    int s=0;
    CHECK(!pthread_create(&t, NULL, waits, &s));
    while (!handler_of(SIGINT, SIG_IGN)) sched_yield();
    CHECK(!posix_spawn(&child, program, NULL, NULL, argv, environ) && done(child, 42));
    int fd=creat("go", 0600);
    CHECK(fd>=0 && !close(fd) && !pthread_join(t, NULL) && s==9<<8 && !unlink("go"));
    return 0;
}
#endif

static int inherited(void) {
    char *argv[]={"self", "state", NULL}, command[5000];
    sigset_t m, old;
    pid_t child;
    self=getpid();
    /* A background job starts with INT and QUIT ignored. */
    CHECK(signal(SIGUSR1, note)!=SIG_ERR && signal(SIGUSR2, SIG_IGN)!=SIG_ERR);
    CHECK(signal(SIGINT, note)!=SIG_ERR && signal(SIGQUIT, SIG_IGN)!=SIG_ERR);
    CHECK(!sigemptyset(&m) && !sigaddset(&m, SIGWINCH) && !sigprocmask(SIG_BLOCK, &m, &old));
    CHECK(!posix_spawn(&child, program, NULL, NULL, argv, environ) && done(child, 42));
    CHECK(snprintf(command, sizeof command, "exec '%s' state", program)<(int)sizeof command);
    CHECK(system(command)==42<<8);
    FILE *f=popen(command, "r");
    CHECK(f && pclose(f)==42<<8);
#ifdef NPK
    int line=overlap(argv);
    if (line) return line;
#endif
    /* The parent keeps its own handlers and mask. */
    CHECK(handler_of(SIGUSR1, note) && handler_of(SIGINT, note) && handler_of(SIGQUIT, SIG_IGN));
    CHECK(!sigprocmask(SIG_SETMASK, &old, &m) && sigismember(&m, SIGWINCH) && !sigismember(&m, SIGUSR1));
    CHECK(signal(SIGUSR1, SIG_DFL)==note && signal(SIGUSR2, SIG_DFL)==SIG_IGN);
    CHECK(signal(SIGINT, SIG_DFL)==note && signal(SIGQUIT, SIG_DFL)==SIG_IGN);
    return 0;
}

int main(int argc, char **argv) {
    if (argc>1) return state();
    program=argv[0];
    int line;
    if ((line=actions()) || (line=exec_calls()) || (line=streams()) || (line=inherited()) || (line=threads())) return line<255 ? line : 255;
    pid_t leader=fork();
    CHECK(leader>=0);
    if (!leader) _exit(group());
    CHECK(done(leader, 0));
    return 0;
}
