; Точка входа ядра: чистит .bss и вызывает kmain()
[bits 32]
section .text.entry progbits alloc exec nowrite align=16
global _start
extern kmain
extern __bss_start
extern __bss_end

_start:
    cld
    mov edi, __bss_start
    mov ecx, __bss_end
    sub ecx, edi
    xor eax, eax
    rep stosb
    call kmain
.hang:
    cli
    hlt
    jmp .hang
