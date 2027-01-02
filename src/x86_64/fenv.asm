; C17 floating-point environment. The x87 and SSE rounding fields are
; offset by three bits. Pending exceptions can originate in either unit.
bits 64
section .text
global fegetround:function, fesetround:function, __npk_rounds:function
global feclearexcept:function, fetestexcept:function, feraiseexcept:function
global fesetexcept:function, fetestexceptflag:function
global fegetexceptflag:function, fesetexceptflag:function
global fegetenv:function, feholdexcept:function, fesetenv:function, feupdateenv:function

fegetround:
    fnstcw [rsp-8]
    movzx eax, word [rsp-8]
    and eax, 0xc00
    ret
__npk_rounds:
    fnstcw [rsp-8]
    movzx ecx, word [rsp-8]
    shr ecx, 9
    and ecx, 6
    mov eax, 0x2d               ; nearest 1, down 3, up 2, toward zero 0
    shr eax, cl
    and eax, 3
    ret
fesetround:
    mov eax, 1
    test edi, ~0xc00
    jnz .invalid
    fnstcw [rsp-8]
    stmxcsr [rsp-4]
    and word [rsp-8], 0xf3ff
    or word [rsp-8], di
    shl edi, 3
    and dword [rsp-4], ~0x6000
    or dword [rsp-4], edi
    fldcw [rsp-8]
    ldmxcsr [rsp-4]
    xor eax, eax
.invalid:
    ret

fetestexcept:
    fnstsw ax
    stmxcsr [rsp-4]
    or eax, [rsp-4]
    and eax, edi
    and eax, 61
    ret
fetestexceptflag:
    movzx eax, word [rdi]
    and eax, esi
    and eax, 61
    ret
fegetexceptflag:
    mov rdx, rdi
    mov edi, esi
    sub rsp, 8
    call fetestexcept
    add rsp, 8
    mov [rdx], ax
    xor eax, eax
    ret
fesetexceptflag:
    movzx ecx, word [rdi]
    mov edi, esi
    jmp setflags
feclearexcept:
    xor ecx, ecx
; Set the flags in ecx and clear the others in edi. Reloading the x87
; environment is slow, so do it only to clear a flag held there.
setflags:
    and edi, 61
    and ecx, edi
    mov edx, ecx
    not edx
    and edx, edi
    fnstsw ax
    test eax, edx
    jz .vector
    not edx
    fnstenv [rsp-40]
    and [rsp-36], dx
    fldenv [rsp-40]
.vector:
    not edi
    stmxcsr [rsp-4]
    mov eax, [rsp-4]
    and edi, eax
    or edi, ecx
    jmp publish
; Either unit can hold a raised flag. Use the cheaper one.
fesetexcept:
feraiseexcept:
    and edi, 61
    stmxcsr [rsp-4]
    mov eax, [rsp-4]
    or edi, eax
publish:
    cmp edi, eax
    je .same
    mov [rsp-4], edi
    ldmxcsr [rsp-4]
.same:
    xor eax, eax
    ret

fegetenv:
    fnstenv [rdi]               ; masks x87 exceptions, restore immediately
    fldenv [rdi]
    stmxcsr [rdi+28]
    xor eax, eax
    ret
feholdexcept:
    fnstenv [rdi]
    fnclex
    stmxcsr [rdi+28]
    mov eax, [rdi+28]
    and eax, ~63
    or eax, 0x1f80
    mov [rsp-4], eax
    ldmxcsr [rsp-4]
    xor eax, eax
    ret
fesetenv:
    cmp rdi, -1
    je .default
    fldenv [rdi]
    ldmxcsr [rdi+28]
    xor eax, eax
    ret
.default:
    fninit
    mov dword [rsp-4], 0x1f80
    ldmxcsr [rsp-4]
    xor eax, eax
    ret
feupdateenv:
    push rdi
    mov edi, 61
    call fetestexcept
    mov edx, eax
    mov rdi, [rsp]
    call fesetenv
    pop rdi
    mov edi, edx
    jmp feraiseexcept

section .note.GNU-split-stack noalloc noexec nowrite progbits
section .note.GNU-no-split-stack noalloc noexec nowrite progbits
section .note.GNU-stack noalloc noexec nowrite progbits

; Conversions in the current rounding mode. Out of range gives the most
; negative integer and raises invalid.
global rint:function, rintf:function, rintl:function
global lrint:function, lrintf:function, lrintl:function
global llrint:function, llrintf:function, llrintl:function
section .text
lrint:
llrint:
    cvtsd2si rax, xmm0
    ret
lrintf:
llrintf:
    cvtss2si rax, xmm0
    ret
lrintl:
llrintl:
    fld tword [rsp+8]
    fistp qword [rsp-8]
    mov rax, [rsp-8]
    ret
; Adding 2^52 leaves no fraction bits. Restore the sign for zeros.
rint:
    movq rax, xmm0
    mov rcx, rax
    btr rax, 63
    mov rdx, 0x4330000000000000
    cmp rax, rdx
    jae .whole
    shr rcx, 63
    shl rcx, 63
    or rdx, rcx
    movq xmm1, rdx
    addsd xmm0, xmm1
    subsd xmm0, xmm1
    movq rax, xmm0
    btr rax, 63
    or rax, rcx
    movq xmm0, rax
    ret
.whole:
    ucomisd xmm0, xmm0
    jnp .done
    addsd xmm0, xmm0
.done:
    ret
rintf:
    movd eax, xmm0
    mov ecx, eax
    btr eax, 31
    mov edx, 0x4b000000
    cmp eax, edx
    jae .whole
    and ecx, 0x80000000
    or edx, ecx
    movd xmm1, edx
    addss xmm0, xmm1
    subss xmm0, xmm1
    movd eax, xmm0
    btr eax, 31
    or eax, ecx
    movd xmm0, eax
    ret
.whole:
    ucomiss xmm0, xmm0
    jnp .done
    addss xmm0, xmm0
.done:
    ret
rintl:
    fld tword [rsp+8]
    frndint
    ret

; Exact x87 partial remainders. C2 means the exponents were too far apart
; to reduce in one instruction. Leave ST0 live only for long double.
; A NaN from operands that were both numbers is a domain error.
%define ERROR_NUMBER 8          ; tls.Thread
%define EDOM 33
section .text
global fmod:function, fmodf:function, fmodl:function
global remainder:function, remainderf:function, remainderl:function
fmod:
    xor edi, edi
    jmp load64
remainder:
    mov edi, 1
load64:
    movsd [rsp-8], xmm1
    fld qword [rsp-8]
    movsd [rsp-8], xmm0
    fld qword [rsp-8]
    mov esi, 8
    jmp reduce
fmodf:
    xor edi, edi
    jmp load32
remainderf:
    mov edi, 1
load32:
    movss [rsp-8], xmm1
    fld dword [rsp-8]
    movss [rsp-8], xmm0
    fld dword [rsp-8]
    mov esi, 4
    jmp reduce
fmodl:
    xor edi, edi
    jmp load80
remainderl:
    mov edi, 1
load80:
    fld tword [rsp+24]
    fld tword [rsp+8]
    mov esi, 16
reduce:
    test edi, edi
    jnz .nearest
    fprem
    jmp .check
.nearest:
    fprem1
.check:
    fnstsw ax
    test ah, 4
    jnz reduce
    fstp st1
    fucomi st0, st0
    jp .nan
.store:
    cmp esi, 16
    je .done
    cmp esi, 4
    je .single
    fstp qword [rsp-8]
    movsd xmm0, [rsp-8]
    ret
.single:
    fstp dword [rsp-8]
    movss xmm0, [rsp-8]
.done:
    ret
.nan:
    cmp esi, 8
    je .nan64
    jb .nan32
    fld tword [rsp+24]
    fld tword [rsp+8]
    fucomip st0, st1
    fstp st0
    jmp .operands
.nan64:
    ucomisd xmm0, xmm1
    jmp .operands
.nan32:
    ucomiss xmm0, xmm1
.operands:
    jp .store
    mov rax, [fs:0]
    mov dword [rax+ERROR_NUMBER], EDOM
    jmp .store

global sqrt:function, sqrtf:function, sqrtl:function
sqrt:
    movapd xmm1, xmm0
    sqrtsd xmm0, xmm0
    ucomisd xmm0, xmm0
    jp .nan
    ret
.nan:
    ucomisd xmm1, xmm1
    jnp domain
    ret
sqrtf:
    movaps xmm1, xmm0
    sqrtss xmm0, xmm0
    ucomiss xmm0, xmm0
    jp .nan
    ret
.nan:
    ucomiss xmm1, xmm1
    jnp domain
    ret
sqrtl:
    fld tword [rsp+8]
    fsqrt
    fucomi st0, st0
    jp .nan
    ret
.nan:
    fld tword [rsp+8]
    fucomip st0, st0
    jnp domain
    ret
domain:
    mov rax, [fs:0]
    mov dword [rax+ERROR_NUMBER], EDOM
    ret
