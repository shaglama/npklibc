#define _GNU_SOURCE
#include <signal.h>
#include <errno.h>
#include <stdint.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <setjmp.h>
#include <time.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
static unsigned char stack_mem[65536];
static volatile sig_atomic_t hits, onstack, reentered, interrupted;
static sigjmp_buf resume;
static jmp_buf outer, inner;
static void receive(int sig, siginfo_t *info, void *ctx) {
    volatile unsigned char marker;
    uintptr_t here = (uintptr_t)&marker;
    if (here >= (uintptr_t)stack_mem && here < (uintptr_t)(stack_mem+sizeof stack_mem))
        onstack = 1;
    if (sig != SIGUSR1 || !info || info->si_signo != sig || !ctx) _exit(101);
    if (++hits == 1) {
        if (raise(sig)) _exit(102);
        reentered = hits == 2;
    }
}
static void jump(int sig) { siglongjmp(resume,sig); }
static void tick(int sig) { interrupted = sig; }

static int exercise(void) {
    sigset_t mask, old, cur;
    CHECK(!sigfillset(&mask) && sigismember(&mask,SIGINT)==1);
    CHECK(!sigdelset(&mask,SIGINT) && sigismember(&mask,SIGINT)==0);
    CHECK(!sigemptyset(&mask) && !sigaddset(&mask,SIGUSR1));
    CHECK(!sigprocmask(SIG_BLOCK,&mask,&old));
    stack_t alt = {.ss_sp=stack_mem, .ss_size=sizeof stack_mem};
    CHECK(!sigaltstack(&alt,NULL));
    struct sigaction a = {.sa_sigaction=receive,.sa_flags=SA_SIGINFO|SA_ONSTACK|SA_NODEFER}, saved;
    CHECK(!sigemptyset(&a.sa_mask) && !sigaction(SIGUSR1,&a,&saved));
    CHECK(!kill(getpid(),SIGUSR1) && !sigpending(&cur) && sigismember(&cur,SIGUSR1)==1 && !hits);
    CHECK(!sigprocmask(SIG_SETMASK,&old,NULL));
    CHECK(hits==2 && onstack && reentered);
    CHECK(!sigaction(SIGUSR1,&saved,&a) && a.sa_sigaction==receive);
    alt.ss_flags=SS_DISABLE; CHECK(!sigaltstack(&alt,NULL));
    CHECK(signal(SIGUSR2,jump)!=SIG_ERR);
    switch (sigsetjmp(resume,1)) {
    case 0: raise(SIGUSR2); return 103;
    case SIGUSR2: break;
    default: return 104;
    }
    CHECK(!sigprocmask(SIG_SETMASK,NULL,&cur) && !sigismember(&cur,SIGUSR2));
    CHECK(signal(SIGUSR2,SIG_IGN)==jump && !raise(SIGUSR2));
    switch (setjmp(outer)) {
    case 0:
        switch (setjmp(inner)) {
        case 0: longjmp(inner,0);
        case 1: longjmp(outer,47);
        default: return 105;
        }
    case 47: break;
    default: return 106;
    }
    switch (_setjmp(outer)) {
    case 0:
        switch (_setjmp(inner)) {
        case 0: _longjmp(inner,0);
        case 1: _longjmp(outer,53);
        default: return 107;
        }
    case 53: break;
    default: return 108;
    }
    struct sigaction timer = {.sa_handler=tick};
    CHECK(!sigemptyset(&timer.sa_mask) && !sigaction(SIGALRM,&timer,NULL));
    /* Keep a second tick available if the child is descheduled between
       arming the timer and entering a blocking call. */
    struct itimerval delay={{0,20000},{0,20000}}, off={{0,0},{0,0}};
    struct timespec req={2,0}, rem={0,0};
    CHECK(!setitimer(ITIMER_REAL,&delay,NULL));
    CHECK(nanosleep(&req,&rem)<0 && errno==EINTR && rem.tv_sec>=1 && interrupted==SIGALRM);
    int pipefd[2]; char b;
    CHECK(!pipe(pipefd) && !setitimer(ITIMER_REAL,&delay,NULL));
    CHECK(read(pipefd[0],&b,1)==-1 && errno==EINTR);
    CHECK(!close(pipefd[0]) && !close(pipefd[1]));
    CHECK(!sigemptyset(&mask) && !setitimer(ITIMER_REAL,&delay,NULL));
    CHECK(sigsuspend(&mask)==-1 && errno==EINTR);
    CHECK(!setitimer(ITIMER_REAL,&off,NULL));
    return 0;
}
int main(void) {
    int status;
    pid_t child=fork();
    CHECK(child>=0);
    if (!child) _exit(exercise());
    CHECK(waitpid(child,&status,0)==child && WIFEXITED(status));
    return WEXITSTATUS(status);
}
