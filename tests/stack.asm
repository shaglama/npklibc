; The return address puts rsp eight bytes below a sixteen-byte boundary.
bits 64
global main:function
extern _exit, _Exit
section .text
main:
    mov rax, rsp
    and eax, 15
    cmp eax, 8
    jne .bad
    cmp edi, 1
    mov edi, 41
    je _exit
    jmp _Exit
.bad:
    mov eax, 1
    ret
section .note.GNU-stack noalloc noexec nowrite progbits
