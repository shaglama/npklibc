; Only the runtime entry points reachable from this C archive.
bits 64
default rel
global npk_raise:function, npk_sys6:function, npk_chain_reset:function, npk_trap:function
global __morestack:function, __morestack_non_split:function
global _exit:function, _Exit:function, __errno_location:function

section .bss
last_site: resd 1
error_number: resd 1
kernel_error: resd 1           ; private, see files.Errors

section .text
__errno_location:
    lea rax, [error_number]
    ret

npk_sys6:
    mov rax, rdi
    mov rdi, rsi
    mov rsi, rdx
    mov rdx, rcx
    mov r10, r8
    mov r8, r9
    mov r9, [rsp + 8]
    syscall
    cmp rax, -4095
    jb .done
    mov ecx, eax
    neg ecx
    mov [kernel_error], ecx
.done:
    ret

npk_chain_reset:
    mov [last_site], edi
    ret

; No allocation or stack use on the trap path. The fault code is in edi
; and last_site is available to a debugger at npk_trap.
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
global open:function, openat:function, fcntl:function
open:
    mov ecx, edx
    mov edx, esi
    mov rsi, rdi
    mov edi, -100
openat:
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
