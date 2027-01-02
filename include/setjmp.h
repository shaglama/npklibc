#ifndef NPKLIBC_SETJMP_H
#define NPKLIBC_SETJMP_H
#include <bits/features.h>
__NPK_BEGIN
typedef long jmp_buf[11];
int setjmp(jmp_buf) __attribute__((returns_twice));
#define setjmp setjmp
__NPK_NORETURN void longjmp(jmp_buf, int);
#if __NPK_POSIX_ANY
typedef long sigjmp_buf[11];
int sigsetjmp(sigjmp_buf, int) __attribute__((returns_twice));
__NPK_NORETURN void siglongjmp(sigjmp_buf, int);
int _setjmp(jmp_buf) __attribute__((returns_twice));
__NPK_NORETURN void _longjmp(jmp_buf, int);
#endif
__NPK_END
#endif
