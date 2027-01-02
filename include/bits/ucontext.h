#ifndef NPKLIBC_BITS_UCONTEXT_H
#define NPKLIBC_BITS_UCONTEXT_H
#include <bits/features.h>
#include <bits/sigset.h>
#include <bits/stack.h>
/* What Linux passes to a SA_SIGINFO handler on x86-64. */
#if __NPK_DEFAULT
typedef long long greg_t, gregset_t[23];
typedef struct {
    unsigned short cwd, swd, ftw, fop;
    unsigned long rip, rdp;
    unsigned mxcsr, mxcr_mask;
    struct { unsigned short significand[4], exponent, padding[3]; } _st[8];
    struct { unsigned element[4]; } _xmm[16];
    unsigned padding[24];
} *fpregset_t;
typedef struct {
    gregset_t gregs;
    fpregset_t fpregs;
    unsigned long long __reserved1[8];
} mcontext_t;
#else
typedef struct { unsigned long __space[32]; } mcontext_t;
#endif
#if __NPK_GNU
enum {
    REG_R8, REG_R9, REG_R10, REG_R11, REG_R12, REG_R13, REG_R14, REG_R15,
    REG_RDI, REG_RSI, REG_RBP, REG_RBX, REG_RDX, REG_RAX, REG_RCX, REG_RSP,
    REG_RIP, REG_EFL, REG_CSGSFS, REG_ERR, REG_TRAPNO, REG_OLDMASK, REG_CR2
};
#endif
typedef struct __npk_ucontext {
    unsigned long uc_flags;
    struct __npk_ucontext *uc_link;
    stack_t uc_stack;
    mcontext_t uc_mcontext;
    sigset_t uc_sigmask;
} ucontext_t;
#endif
