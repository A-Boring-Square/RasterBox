; Copyright (c) 2026 A-Boring-Square
;
; Permission is hereby granted, free of charge, to any person obtaining a copy
; of this software and associated documentation files (the "Software"), to deal
; in the Software without restriction, including without limitation the rights
; to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
; copies of the Software, and to permit persons to whom the Software is
; furnished to do so, subject to the following conditions:
;
; The above copyright notice and this permission notice shall be included in all
; copies or substantial portions of the Software.
;
; THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
; IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
; FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
; AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
; LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
; OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
; SOFTWARE.

[BITS 64]
section .text.entry
global _start
extern kmain
extern __bss_start
extern __bss_end

_start:
    push rdi ; save RasterBootInfo* (0xFFFFFFFF835F0000)

    ; enable x87 FPU & SSE/SSE2
    mov rax, cr0
    and ax, 0xFFFB ; clear CR0.EM (bit 2: disable FPU emulation)
    or ax, 0x0002 ; set CR0.MP (bit 1: monitor coprocessor)
    mov cr0, rax

    mov rax, cr4
    or ax, (3 << 9) ; set CR4.OSFXSR (bit 9) & CR4.OSXMMEXCPT (bit 10)
    mov cr4, rax

    fninit ; initialize x87 FPU control/status/tag words

    ; zero .bss section
    mov rdi, __bss_start
    mov rcx, __bss_end
    sub rcx, rdi
    xor eax, eax
    rep stosb

    pop rdi ; restore RasterBootInfo* into RDI
    call kmain

.hang:
    cli
    hlt
    jmp .hang