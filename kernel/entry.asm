[BITS 64]
section .text.entry
global _start
extern kmain
extern __bss_start
extern __bss_end

_start:
    push rdi ; Save RasterBootInfo* (0xFFFFFFFF835F0000)

    ; Enable x87 FPU & SSE/SSE2
    mov rax, cr0
    and ax, 0xFFFB ; Clear CR0.EM (bit 2: disable FPU emulation)
    or ax, 0x0002 ; Set CR0.MP (bit 1: monitor coprocessor)
    mov cr0, rax

    mov rax, cr4
    or ax, (3 << 9) ; Set CR4.OSFXSR (bit 9) & CR4.OSXMMEXCPT (bit 10)
    mov cr4, rax

    fninit ; Initialize x87 FPU control/status/tag words

    ; Zero .bss section
    mov rdi, __bss_start
    mov rcx, __bss_end
    sub rcx, rdi
    xor eax, eax
    rep stosb

    pop rdi ; Restore RasterBootInfo* into RDI
    call kmain

.hang:
    cli
    hlt
    jmp .hang