#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
static int done(pid_t child, int code) {
    int s;
    return waitpid(child,&s,0)==child && WIFEXITED(s) && WEXITSTATUS(s)==code;
}
int main(void) {
    CHECK(!setenv("PATH","/no/such/place:/bin:/usr/bin",1));
    char *argv[]={"sh","-c","test \"$PROBE\" = child || exit 2; exit 17",NULL};
    char *env[]={"PROBE=child",NULL};
    pid_t parent=getpid();
    for (int i=0;i<6;i++) {
        pid_t child=fork();
        CHECK(child>=0);
        if (!child) {
            if (getppid()!=parent) _exit(92);
            if (i==0) execve("/bin/sh",argv,env);
            if (i==1) execle("/bin/sh","sh","-c",argv[2],(char *)0,env);
            if (i==2) execlp("sh","sh","-c","exit 17",(char *)0);
            if (i==3) execl("/bin/sh","sh","-c","exit 17",(char *)0);
            if (setenv("PROBE","child",1)) _exit(93);
            if (i==4) execv("/bin/sh",argv);
            if (i==5) execvp("sh",argv);
            _exit(94);
        }
        CHECK(done(child,17));
    }
    CHECK(execvp("no-npk-program",argv)==-1 && errno==ENOENT);
    int s;
    pid_t child=fork();
    CHECK(child>=0);
    if (!child) { raise(SIGTERM); _exit(95); }
    CHECK(wait(&s)==child && WIFSIGNALED(s) && WTERMSIG(s)==SIGTERM);
    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attr;
    sigset_t mask;
    short flags=0;
    CHECK(!sigemptyset(&mask) && !sigaddset(&mask,SIGUSR2));
    CHECK(!posix_spawnattr_init(&attr) && !posix_spawnattr_setsigmask(&attr,&mask));
    CHECK(!posix_spawnattr_setsigdefault(&attr,&mask) && !posix_spawnattr_setpgroup(&attr,0));
    CHECK(!posix_spawnattr_setflags(&attr,POSIX_SPAWN_SETSIGMASK|POSIX_SPAWN_SETSIGDEF|POSIX_SPAWN_SETPGROUP));
    CHECK(!posix_spawnattr_getflags(&attr,&flags) && (flags&POSIX_SPAWN_SETSIGDEF));
    CHECK(!sigemptyset(&mask) && !posix_spawnattr_getsigmask(&attr,&mask) && sigismember(&mask,SIGUSR2));
    CHECK(!posix_spawnattr_getsigdefault(&attr,&mask) && sigismember(&mask,SIGUSR2));
    pid_t group=1;
    CHECK(!posix_spawnattr_getpgroup(&attr,&group) && !group);
    CHECK(!posix_spawn_file_actions_init(&actions));
    char path[]="result";
    CHECK(!posix_spawn_file_actions_addopen(&actions,7,path,O_CREAT|O_TRUNC|O_WRONLY,0600));
    path[0]='x';
    CHECK(!posix_spawn_file_actions_adddup2(&actions,7,1) && !posix_spawn_file_actions_addclose(&actions,7));
    argv[2]="printf '%s' \"$PROBE\"; exit 27";
    CHECK(!posix_spawnp(&child,"sh",&actions,&attr,argv,env) && done(child,27));
    CHECK(!posix_spawnattr_destroy(&attr) && !posix_spawn_file_actions_destroy(&actions));
    int fd=open("result",O_RDONLY);
    char b[64];
    CHECK(fd>=0 && read(fd,b,sizeof b)==5 && !memcmp(b,"child",5) && !close(fd) && !unlink("result"));
    CHECK(posix_spawn(&child,"/no/npk",NULL,NULL,argv,env)==ENOENT);
    CHECK(!posix_spawn_file_actions_init(&actions));
    CHECK(!posix_spawn_file_actions_addopen(&actions,0,"missing",O_RDONLY,0));
    CHECK(posix_spawn(&child,"/bin/sh",&actions,NULL,argv,env)==ENOENT);
    CHECK(!posix_spawn_file_actions_destroy(&actions));
    CHECK(system(NULL));
    s=system("exit 23");
    CHECK(WIFEXITED(s) && WEXITSTATUS(s)==23);
    FILE *f=popen("printf 'abc'; exit 13","r");
    CHECK(f && fread(b,1,sizeof b,f)==3 && !memcmp(b,"abc",3));
    s=pclose(f); CHECK(WIFEXITED(s) && WEXITSTATUS(s)==13);
    f=popen("cat >out","w");
    CHECK(f && fwrite("a\0z",1,3,f)==3 && pclose(f)==0);
    fd=open("out",O_RDONLY);
    CHECK(fd>=0 && read(fd,b,sizeof b)==3 && !memcmp(b,"a\0z",3) && !close(fd) && !unlink("out"));
    CHECK(waitpid(-1,&s,WNOHANG)==-1 && errno==ECHILD);
    return 0;
}
