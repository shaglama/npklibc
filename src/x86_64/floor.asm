; Only the runtime entry points reachable from this C archive.
bits 64
default rel
global npk_raise:function, npk_sys6:function, npk_chain_reset:function, npk_trap:function
global __morestack:function, __morestack_non_split:function
global _exit:function, _Exit:function, __errno_location:function

section .bss
last_site: resd 1
error_number: resd 1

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
