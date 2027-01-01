; Kernel entry for ld-npk.so.1. No GOT data, no relocations or libc calls.
bits 64
default rel
global _start:function, npk_sys6:function, npk_chain_reset:function
global __morestack:function, __morestack_non_split:function, npk_raise:function, npk_trap:function
extern __npk_load, __ehdr_start

section .bss
align 16
boot: resb 432

section .text
_start:
    xor ebp, ebp
    mov r12, rsp
    lea rsi, [boot]
    mov [rsi], rsi
    lea rax, [rsp - 65536]       ; bounded bootstrap frames on the kernel stack
    mov [rsi + 112], rax
    mov edi, 0x1002
    mov eax, 158                 ; ARCH_SET_FS
    syscall
    test rax, rax
    js npk_trap
    mov rdi, r12
    lea rsi, [__ehdr_start]
    lea rdx, [.descriptor]
    lea rcx, [.undefined]
    call __npk_load
    test rax, rax
    jz npk_trap
    mov r15, rax
    mov r14d, 0x4e504b32
    xor edx, edx
    mov rsp, r12
    jmp [r15]                    ; AT_ENTRY with the original stack

; TLSDESC calls pass the pair in RAX and preserve all other registers.
; A resolved reference holds the constant offset from FS. An absent
; weak reference needs a thread-specific offset that yields NULL.
.descriptor:
    mov rax, [rax + 8]
    ret
.undefined:
    mov rax, [rax + 8]
    sub rax, [fs:0]
    ret

; Raw syscall bridge. No cancellation or libc errno before process entry.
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
    mov [fs:16], edi
    ret

__morestack:
__morestack_non_split:
npk_raise:
npk_trap:
    mov edi, 126
    mov eax, 231
    syscall
    ud2

section .note.GNU-split-stack noalloc noexec nowrite progbits
section .note.GNU-no-split-stack noalloc noexec nowrite progbits
section .note.GNU-stack noalloc noexec nowrite progbits
