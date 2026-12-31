; Linux x86-64 static entry. Save the kernel's initial stack for argv
; and environ. Give the C program its own stack with a guard page.
bits 64
default rel
global _start:function, environ:data, getpagesize:function, __npk_vdso:data
extern main, _Exit, exit

section .bss
align 16
tcb: resb 120                   ; self at +0, LLVM split-stack limit at +112
environ: resq 1
__npk_vdso: resq 1
page_size: resd 1

section .text
_start:
    xor ebp, ebp
    mov r12, rsp
    ; Find AT_PAGESZ and the optional AT_SYSINFO_EHDR beyond argv and the NUL-terminated environment.
    mov rcx, [r12]
    lea rdx, [r12 + rcx*8 + 16]
    mov [environ], rdx
.env:
    cmp qword [rdx], 0
    lea rdx, [rdx + 8]
    jne .env
.aux:
    mov rcx, [rdx]
    test rcx, rcx
    jz .ready
    cmp rcx, 33                ; AT_SYSINFO_EHDR
    jne .page
    mov rax, [rdx + 8]
    mov [__npk_vdso], rax
.page:
    cmp rcx, 6
    jne .next
    cmp qword [rdx + 8], 4096   ; allocator and guard layout require this ABI
    jne .failed
    mov dword [page_size], 4096
.next:
    add rdx, 16
    jmp .aux
.ready:
    cmp dword [page_size], 4096
    jne .failed
    mov eax, 9                  ; mmap 8 MiB plus a page
    xor edi, edi
    mov esi, 0x801000
    mov edx, 3                  ; read, write
    mov r10d, 0x22              ; private, anonymous
    mov r8, -1
    xor r9d, r9d
    syscall
    test rax, rax
    js .failed
    mov rdi, rax
    lea rsp, [rax + 0x801000]
    lea rcx, [rax + 0x2000]     ; leave another page for trap handling
    mov [tcb + 112], rcx
    mov eax, 10                 ; mprotect the lowest page
    mov esi, 4096
    xor edx, edx
    syscall
    test rax, rax
    js .failed
    lea rsi, [tcb]
    mov [tcb], rsi
    mov edi, 0x1002             ; ARCH_SET_FS
    mov eax, 158                ; arch_prctl
    syscall
    test rax, rax
    js .failed
    mov rdi, [r12]
    lea rsi, [r12 + 8]
    mov rdx, [environ]
    call main
    mov edi, eax
    call exit
.failed:
    mov edi, 126
    jmp _Exit

getpagesize:
    mov eax, [page_size]
    ret

section .note.GNU-stack noalloc noexec nowrite progbits
