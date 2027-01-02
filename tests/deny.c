/* deny FAMILY PROGRAM ARG...: run a program for which socket() reports EAFNOSUPPORT
   for one address family, like a kernel or a sandbox without it. */
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc<3) return 2;
    struct sock_filter code[]={
        BPF_STMT(BPF_LD|BPF_W|BPF_ABS,offsetof(struct seccomp_data,nr)),
        BPF_JUMP(BPF_JMP|BPF_JEQ|BPF_K,SYS_socket,0,3),
        BPF_STMT(BPF_LD|BPF_W|BPF_ABS,offsetof(struct seccomp_data,args[0])),
        BPF_JUMP(BPF_JMP|BPF_JEQ|BPF_K,atoi(argv[1]),0,1),
        BPF_STMT(BPF_RET|BPF_K,SECCOMP_RET_ERRNO|EAFNOSUPPORT),
        BPF_STMT(BPF_RET|BPF_K,SECCOMP_RET_ALLOW),
    };
    struct sock_fprog prog={sizeof code/sizeof *code,code};
    if (prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0) || prctl(PR_SET_SECCOMP,SECCOMP_MODE_FILTER,&prog)) return 3;
    execv(argv[2],argv+2);
    return 4;
}
