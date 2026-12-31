; Test-only Linux thread entry, with no dependency on a pthread library.
; launch(stack_top, tp, &tid, arg). Parent keeps ownership until clear_tid.
bits 64
default rel
global launch:function, join_tid:function, private_error:function, last_site:function
extern worker, __npk_tls_dtors
section .text
launch:
    mov r8, rsi                 ; CLONE_SETTLS
    lea rsi, [rdi - 16]
    mov [rsi], rcx
    mov r10, rdx                ; child clears the parent's tid word
    ; VM, FS, FILES, SIGHAND, THREAD, SYSVSEM, SETTLS, PARENT_SETTID, CHILD_CLEARTID
    mov edi, 0x3d0f00
    mov eax, 56
    syscall
    test rax, rax
    jnz .parent
    xor ebp, ebp
    mov rdi, [rsp]
    call worker
    call __npk_tls_dtors
    xor edi, edi
    mov eax, 60                 ; exit only this thread
    syscall
    ud2
.parent:
    ret

join_tid:
    mov edx, [rdi]
    test edx, edx
    jz .done
    xor esi, esi                ; FUTEX_WAIT, kernel wakes on clear_tid
    xor r10d, r10d
    mov eax, 202
    syscall
    jmp join_tid
.done:
    ret

private_error:
    mov eax, [fs:12]
    ret
last_site:
    mov eax, [fs:16]
    ret
section .note.GNU-stack noalloc noexec nowrite progbits
