; Only the runtime entry points reachable from this C archive.
bits 64
default rel
global npk_raise:function, npk_sys6:function, npk_chain_reset:function, npk_trap:function
global __morestack:function, __morestack_non_split:function
global _exit:function, _Exit:function, __errno_location:function
global __stack_chk_fail:function, __stack_chk_fail_local:function

; tls.Thread. The signal dispositions themselves remain process-wide.
%define ERROR_NUMBER 8
%define KERNEL_ERROR 12
%define LAST_SITE 16
%define REQUESTED 160
%define DISABLED 164
%define ASYNC 168
%define SAVED_RIP 168           ; Linux x86-64 ucontext, gregs[REG_RIP]
%define SIGNAL_MASK 296         ; and its uc_sigmask

section .bss
global npk_handlers:data
npk_handlers: resq 65
global __npk_cpu_caps:data
__npk_cpu_caps: resd 1
global __npk_identity_change:data hidden
alignb 8
__npk_identity_change: resq 5   ; identity.Change

section .text
__errno_location:
    mov rax, [fs:0]
    add rax, ERROR_NUMBER
    ret

npk_sys6:
    mov rax, rdi
    mov rdi, rsi
    mov rsi, rdx
    mov rdx, rcx
    mov r10, r8
    mov r8, r9
    mov r9, [rsp + 8]
    ; Only calls explicitly tagged in the source are cancellation points.
    ; Private tag 4096 is removed before entering Linux.
    test eax, 4096
    jnz .guarded
    syscall
.result:
    cmp rax, -4095
    jb .done
    mov ecx, eax
    neg ecx
    mov [fs:KERNEL_ERROR], ecx
.done:
    ret

.guarded:
    sub eax, 4096
.check:
    cmp dword [fs:REQUESTED], 0
    je .call
    cmp dword [fs:DISABLED], 0
    je .cancel
.call:
    syscall
.return:
    ; A nonrestartable syscall may come back with EINTR. A completed
    ; transfer (including a short one) always returns its real result.
    cmp rax, -4
    jne .result
    cmp dword [fs:REQUESTED], 0
    je .result
    cmp dword [fs:DISABLED], 0
    jne .result
.cancel:
    mov rax, -125               ; ECANCELED, unwind in the owning wrapper
    jmp .result

global __npk_cancel_signal:function
extern pthread_exit
__npk_cancel_signal:
    cmp dword [fs:REQUESTED], 0
    je .done
    cmp dword [fs:DISABLED], 0
    jne .done
    cmp dword [fs:ASYNC], 0
    jne .async
    ; This covers the gap after the flag load and SA_RESTART's rewind
    ; to the syscall instruction. Return through the kernel's restorer.
    mov rax, [rdx + SAVED_RIP]
    lea rcx, [npk_sys6.check]
    cmp rax, rcx
    jb .again
    lea rcx, [npk_sys6.return]
    cmp rax, rcx
    jae .again
    lea rcx, [npk_sys6.cancel]
    mov [rdx + SAVED_RIP], rcx
.done:
    ret
.again:
    ; Another handler may be running above a blocked call, which Linux
    ; will restart. Hold signal 32 back in the interrupted frame and
    ; queue it again, so that it arrives as soon as that frame returns.
    or dword [rdx + SIGNAL_MASK], 0x80000000
    mov eax, 39                 ; getpid
    syscall
    mov edi, eax
    mov eax, 186                ; gettid
    syscall
    mov esi, eax
    mov edx, 32
    mov eax, 234                ; tgkill
    syscall
    ret
.async:
    lea rcx, [async_exit]
    mov [rdx + SAVED_RIP], rcx
    ret
async_exit:
    ; The interrupted stack need not be call-aligned. Keep its red zone.
    sub rsp, 128
    and rsp, -16
    mov rdi, -1
    call pthread_exit
    ud2

; Repeat one identity system call in this task, then report to the
; requester. Nothing here depends on the thread's record or stack limit.
global __npk_identity_signal:function hidden
__npk_identity_signal:
    lea r8, [__npk_identity_change]
    mov eax, [r8]
    mov rdi, [r8 + 8]
    mov rsi, [r8 + 16]
    mov rdx, [r8 + 24]
    syscall
    lea rdi, [__npk_identity_change + 32]
    test rax, rax
    jns .report
    mov dword [rdi + 4], 1
.report:
    lock dec dword [rdi]
    jnz .done
    mov esi, 129                ; FUTEX_WAKE_PRIVATE
    mov edx, 1
    mov eax, 202
    syscall
.done:
    ret

npk_chain_reset:
    mov [fs:LAST_SITE], edi
    ret

; No allocation or stack use on the trap path. The fault code is in edi
; and the current thread's last site is at FS+16.
__stack_chk_fail:
__stack_chk_fail_local:
__morestack:
__morestack_non_split:
npk_raise:
npk_trap:
    mov edi, 125
_exit:
_Exit:
    mov eax, 231                ; exit_group
    syscall
    ud2

; These leaf routines fit within crt1's reserve and need no stack growth.
section .note.GNU-split-stack noalloc noexec nowrite progbits
section .note.GNU-no-split-stack noalloc noexec nowrite progbits
section .note.GNU-stack noalloc noexec nowrite progbits

; SysV integer varargs arrive in GP registers. Do not consume a mode for
; calls without O_CREAT or __O_TMPFILE, or a third word for fcntl getters.
section .text
extern __npk_openat, __npk_fcntl
global open:function, open64:function, openat:function, openat64:function, fcntl:function
open:
open64:
    mov ecx, edx
    mov edx, esi
    mov rsi, rdi
    mov edi, -100
openat:
openat64:
    test edx, 0x400040
    jnz .mode
    xor ecx, ecx
.mode:
    jmp __npk_openat

fcntl:
    cmp esi, 1
    je .getter
    cmp esi, 3
    je .getter
    cmp esi, 1032
    jne .forward
.getter:
    xor edx, edx
.forward:
    jmp __npk_fcntl

; The optional mremap destination is in r8 only for MREMAP_FIXED.
extern __npk_mremap, __npk_ioctl, __npk_semctl
global mremap:function, ioctl:function, semctl:function
mremap:
    test ecx, 2
    jnz .forward
    xor r8d, r8d
.forward:
    jmp __npk_mremap

; Linux interprets the third register according to the device request.
ioctl:
    cmp esi, 0x5450             ; FIONCLEX and FIOCLEX take no argument
    je .noarg
    cmp esi, 0x5451
    jne .forward
.noarg:
    xor edx, edx
.forward:
    jmp __npk_ioctl

; System V semctl takes an optional fourth union semun argument in rcx only for
; IPC_SET(1), IPC_STAT(2), IPC_INFO(3), GETALL(13), SETVAL(16), SETALL(17),
; SEM_STAT(18), SEM_INFO(19), SEM_STAT_ANY(20).
semctl:
    cmp edx, 1
    je .arg
    cmp edx, 2
    je .arg
    cmp edx, 3
    je .arg
    cmp edx, 13
    je .arg
    cmp edx, 16
    je .arg
    cmp edx, 17
    je .arg
    cmp edx, 18
    je .arg
    cmp edx, 19
    je .arg
    cmp edx, 20
    je .arg
    xor ecx, ecx
.arg:
    jmp __npk_semctl

; Linux passes the signal number, siginfo and ucontext in the first
; three argument registers. Preserve the private syscall error over calls
; into the application, including handlers nested on an alternate stack.
global npk_deliver:function, npk_restore:function
npk_deliver:
    sub rsp, 72
    mov [rsp + 24], rdi
    mov [rsp + 32], rsi
    mov [rsp + 40], rdx
    mov eax, [fs:KERNEL_ERROR]
    mov [rsp + 48], eax
    mov rax, [fs:112]
    mov [rsp + 56], rax
    xor edi, edi
    mov rsi, rsp
    mov eax, 131                ; sigaltstack(NULL, &current)
    syscall
    test eax, eax
    jnz .invoke
    test dword [rsp + 8], 1     ; SS_ONSTACK
    jz .invoke
    mov rax, [rsp]
    add rax, 512
    mov [fs:112], rax
.invoke:
    mov edi, [rsp + 24]
    mov rsi, [rsp + 32]
    mov rdx, [rsp + 40]
    lea rax, [npk_handlers]
    call [rax + rdi*8]
    mov rax, [rsp + 56]
    mov [fs:112], rax
    mov eax, [rsp + 48]
    mov [fs:KERNEL_ERROR], eax
    add rsp, 72
    ret
npk_restore:
    mov eax, 15                 ; rt_sigreturn
    syscall
    ud2

; jmp_buf stores the six callee-saved registers, post-return rsp, rip,
; Nitpick stack limit, mask flag and the kernel's 64-bit signal mask.
global setjmp:function, _setjmp:function, sigsetjmp:function
global longjmp:function, _longjmp:function, siglongjmp:function
setjmp:
_setjmp:
    xor esi, esi
sigsetjmp:
    mov [rdi], rbx
    mov [rdi + 8], rbp
    mov [rdi + 16], r12
    mov [rdi + 24], r13
    mov [rdi + 32], r14
    mov [rdi + 40], r15
    lea rax, [rsp + 8]
    mov [rdi + 48], rax
    mov rax, [rsp]
    mov [rdi + 56], rax
    mov rax, [fs:112]
    mov [rdi + 64], rax
    mov [rdi + 72], esi
    test esi, esi
    jz .saved
    lea rdx, [rdi + 80]
    xor esi, esi
    xor edi, edi
    mov r10d, 8
    mov eax, 14
    syscall
.saved:
    xor eax, eax
    ret
longjmp:
_longjmp:
siglongjmp:
    mov r8, rdi
    mov r9d, esi
    cmp dword [r8 + 72], 0
    je .resume
    lea rsi, [r8 + 80]
    mov edi, 2
    xor edx, edx
    mov r10d, 8
    mov eax, 14
    syscall
.resume:
    mov rax, [r8 + 64]
    mov [fs:112], rax
    mov rbx, [r8]
    mov rbp, [r8 + 8]
    mov r12, [r8 + 16]
    mov r13, [r8 + 24]
    mov r14, [r8 + 32]
    mov r15, [r8 + 40]
    mov rsp, [r8 + 48]
    mov eax, r9d
    test eax, eax
    jnz .go
    inc eax
.go:
    jmp [r8 + 56]
