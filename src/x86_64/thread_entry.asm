; Linux x86-64 clone and the last instructions on a detached stack.
bits 64
default rel
global __npk_launch:function, __npk_end:function, __npk_vfork:function
extern __npk_start, __npk_vfork_child

section .text.__npk_launch progbits alloc exec nowrite
; (thread pointer, function, argument, returns int). The child inherits the caller's
; registers but has its own stack. Return only on the parent stack.
__npk_launch:
    mov r8, rdi                 ; CLONE_SETTLS
    mov rax, [rdi + 72]         ; usable low address
    add rax, [rdi + 80]         ; usable length
    and rax, -16
    sub rax, 32
    mov [rax + 16], ecx
    mov [rax], rsi
    mov [rax + 8], rdx
    mov rsi, rax
    lea rdx, [rdi + 96]         ; PARENT_SETTID and CHILD_CLEARTID
    mov r10, rdx
    ; VM, FS, FILES, SIGHAND, THREAD, SYSVSEM, SETTLS, PARENT_SETTID, CHILD_CLEARTID
    mov edi, 0x3d0f00
    mov eax, 56
    syscall
    test rax, rax
    jnz .parent
    xor ebp, ebp
    pop rdi
    pop rsi
    mov edx, [rsp]
    add rsp, 16
    call __npk_start
    ud2
.parent:
    ret

section .text.__npk_vfork progbits alloc exec nowrite
; (launch.Launch) returns the child's process ID or a negative error number.
; The child runs on its own stack and never comes back here.
__npk_vfork:
    mov r9, rdi
    mov rdi, [r9]               ; flags
    mov rsi, [r9 + 8]           ; stack
    mov r8, [r9 + 16]           ; CLONE_SETTLS
    xor edx, edx
    xor r10d, r10d
    mov eax, 56
    syscall
    test rax, rax
    jz .child
    ret
.child:
    xor ebp, ebp
    mov rdi, r9
    call __npk_vfork_child
    ud2

section .text.__npk_end progbits alloc exec nowrite
; With signals blocked and clear_child_tid disarmed, a detached thread
; can release both mappings without returning or touching either again.
__npk_end:
    test edi, edi
    jz .leave
    mov r8, [fs:72]
    mov r9, [fs:80]
    mov r10, [fs:120]           ; negative for a borrowed stack
    mov rdi, [fs:24]
    mov rsi, [fs:32]
    test rdi, rdi
    jz .stack
    mov eax, 11
    syscall
.stack:
    test r10, r10
    js .leave
    mov rdi, r8
    sub rdi, r10
    lea rsi, [r9 + r10]
    mov eax, 11
    syscall
.leave:
    xor edi, edi
    mov eax, 60                 ; exit only this Linux task
    syscall
    ud2

section .note.GNU-split-stack noalloc noexec nowrite progbits
section .note.GNU-no-split-stack noalloc noexec nowrite progbits
section .note.GNU-stack noalloc noexec nowrite progbits
