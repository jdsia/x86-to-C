section .text
bits 64
default rel

global saxpy_asm

saxpy_asm:
    test ecx, ecx
    jle .done

    movsxd rcx, ecx
    mov r10, [rsp + 40]
    xor rax, rax

.loop:
    movss xmm0, [r8 + rax * 4]
    mulss xmm0, xmm1
    addss xmm0, [r9 + rax * 4]
    movss [r10 + rax * 4], xmm0

    inc rax
    cmp rax, rcx
    jl .loop

.done:
    ret
