; Linux x86-64 entry. Save the kernel's initial stack for argv
; and environ. Give the C program its own stack with a guard page.
bits 64
default rel
global _start:function, environ:data, getpagesize:function weak, __npk_vdso:data, __npk_secure:data, __npk_signal_frame:data
global __npk_fini:function
global __dso_handle:data weak hidden
extern main, _Exit, exit, __npk_tls_init, __ehdr_start
extern __preinit_array_start, __preinit_array_end, __init_array_start, __init_array_end
extern __fini_array_start, __fini_array_end
%ifdef STATIC_PIE
extern __npk_relocate
%endif

section .bss
align 16
tcb: resb 448                   ; tls.Thread, also used before reading PT_TLS
environ: resq 1
__npk_vdso: resq 1
%ifdef SHARED
extern __npk_lifecycle
cursor: resq 4                  ; lifecycle.Cursor
%else
fini_cursor: resq 1
%endif
__dso_handle: resq 1            ; static image token for __cxa_thread_atexit
page_size: resd 1
__npk_secure: resd 1            ; AT_SECURE, for secure_getenv
__npk_signal_frame: resq 1      ; AT_MINSIGSTKSZ, for sysconf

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
    mov r13, rdx                ; first auxiliary vector entry
.aux:
    mov rcx, [rdx]
    test rcx, rcx
    jz .ready
    cmp rcx, 23                ; AT_SECURE
    jne .frame
    mov eax, [rdx + 8]
    mov [__npk_secure], eax
.frame:
    cmp rcx, 51                ; AT_MINSIGSTKSZ
    jne .vdso
    mov rax, [rdx + 8]
    mov [__npk_signal_frame], rax
.vdso:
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
    ; Nitpick can now use checked frames. A program without a static
    ; TLS image keeps this bootstrap record for the life of main.
    ; Use the linker's bounds for all modes. All references before
    ; relocation are PC-relative. Keep the stack aligned for calls.
    lea rax, [__fini_array_end]
    push rax
    lea rax, [__fini_array_start]
    push rax
    lea rax, [__init_array_end]
    push rax
    lea rax, [__init_array_start]
    push rax
    lea rax, [__preinit_array_end]
    push rax
    lea rax, [__preinit_array_start]
    push rax
    lea rsi, [__ehdr_start]
%ifdef SHARED
    ; The interpreter has fixed up this image. r15 points at the sealed
    ; startup layout and the first word must name this entry.
    cmp r14d, 0x4e504b33
    jne .failed
    lea rax, [_start]
    cmp [r15], rax
    jne .failed
    mov rdx, r15
%else
%ifdef STATIC_PIE
    mov rdi, r13
    lea rdx, [_start]
    mov rcx, rsp
    call __npk_relocate
    test rax, rax
    js .failed
    mov rsi, rax
%else
    cmp word [rsi + 16], 2       ; ET_EXEC only
    jne .failed
    xor esi, esi
%endif
    xor edx, edx
%endif
    mov rdi, r13
%ifdef SHARED
    call __npk_tls_init wrt ..plt
%else
    call __npk_tls_init
%endif
    test rax, rax
    jz .failed
    lea rsi, [tcb]
    cmp rax, rsi
    je .enter
    mov rsi, rax
    mov edi, 0x1002
    mov eax, 158
    syscall
    test rax, rax
    js .failed
.enter:
    ; Signals 32 and 33 belong to the runtime, even across exec.
    push 3
    shl qword [rsp], 31
    mov eax, 14
    mov edi, 1
    mov rsi, rsp
    xor edx, edx
    mov r10d, 8
    syscall
    add rsp, 8
%ifdef SHARED
.next_start:
    xor edi, edi
    lea rsi, [cursor]
    call __npk_lifecycle wrt ..plt
    test rax, rax
    jz .started
    mov rdi, [r12]
    lea rsi, [r12 + 8]
    mov rdx, [environ]
    call rax
    jmp .next_start
.started:
%else
    mov rax, [rsp + 40]
    mov [fini_cursor], rax
    xor r13d, r13d
.array:
    mov r14, [rsp + r13]
    mov r15, [rsp + r13 + 8]
.next_init:
    cmp r14, r15
    jae .complete
    mov rdi, [r12]
    lea rsi, [r12 + 8]
    mov rdx, [environ]
    call [r14]
    add r14, 8
    jmp .next_init
.complete:
    add r13, 16
    cmp r13, 32
    jb .array
%endif
    add rsp, 48
    mov rdi, [r12]
    lea rsi, [r12 + 8]
    mov rdx, [environ]
    call main
    mov edi, eax
%ifdef SHARED
    call exit wrt ..plt
%else
    call exit
%endif
.failed:
    mov edi, 126
%ifdef SHARED
    mov eax, 231
    syscall
    ud2
%else
    jmp _Exit
%endif

; Remove the next finalizer before invoking it, even on nested exit.
__npk_fini:
    sub rsp, 8
.next:
%ifdef SHARED
    mov edi, 1
    lea rsi, [cursor]
    call __npk_lifecycle wrt ..plt
    test rax, rax
    jz .done
    call rax
%else
    mov rax, [fini_cursor]
    lea rcx, [__fini_array_start]
    cmp rax, rcx
    jbe .done
    sub rax, 8
    mov [fini_cursor], rax
    call [rax]
%endif
    jmp .next
.done:
    add rsp, 8
    ret

getpagesize:
    mov eax, [page_size]
    ret

section .note.GNU-split-stack noalloc noexec nowrite progbits
section .note.GNU-no-split-stack noalloc noexec nowrite progbits
section .note.GNU-stack noalloc noexec nowrite progbits
