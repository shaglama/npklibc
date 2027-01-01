#ifndef NPKLIBC_SETJMP_H
#define NPKLIBC_SETJMP_H
#include <bits/features.h>
typedef long jmp_buf[11];
int setjmp(jmp_buf) __attribute__((returns_twice));
#define setjmp setjmp
_Noreturn void longjmp(jmp_buf, int);
#if __NPK_POSIX_ANY
typedef long sigjmp_buf[11];
int sigsetjmp(sigjmp_buf, int) __attribute__((returns_twice));
_Noreturn void siglongjmp(sigjmp_buf, int);
int _setjmp(jmp_buf) __attribute__((returns_twice));
_Noreturn void _longjmp(jmp_buf, int);
#endif
#endif
