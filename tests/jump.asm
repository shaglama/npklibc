; Check all SysV callee-saved registers across a nonlocal return.
bits 64
default rel
extern setjmp, longjmp
global main:function
section .bss
saved: resq 11
section .text
main:
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15
    sub rsp, 8
    mov ebx, 7
    mov ebp, 8
    mov r12d, 9
    mov r13d, 10
    mov r14d, 11
    mov r15d, 12
    lea rdi, [saved]
    call setjmp
    test eax, eax
    jnz .back
    xor ebx, ebx
    xor ebp, ebp
    xor r12d, r12d
    xor r13d, r13d
    xor r14d, r14d
    xor r15d, r15d
    lea rdi, [saved]
    xor esi, esi
    call longjmp
    ud2
.back:
    cmp eax, 1
    mov eax, 1
    jne .done
    cmp rbx, 7
    jne .done
    cmp rbp, 8
    jne .done
    cmp r12, 9
    jne .done
    cmp r13, 10
    jne .done
    cmp r14, 11
    jne .done
    cmp r15, 12
    jne .done
    xor eax, eax
.done:
    add rsp, 8
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    ret
section .note.GNU-stack noalloc noexec nowrite progbits
