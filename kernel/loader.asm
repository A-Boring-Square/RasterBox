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
section .text

global LoaderEnterRing3Asm
global LoaderExitRing3Asm
global IsrGameFaultStub

extern LoaderHandleCpuFault

; uint64_t LoaderEnterRing3Asm(uint64_t entry_rip, uint64_t user_rsp, uint64_t *saved_rsp_out)
; saves callee saved registers & kernel RSP, then transitions to ring 3 via iretq.
LoaderEnterRing3Asm:
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15

    ; Save kernel RSP so LoaderExitRing3Asm can restore directly to this frame
    mov [rdx], rsp

    ; load ring 3 user data selector (0x18 | RPL 3 = 0x1B) into data segment registers
    mov ax, 0x1B
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    ; build iretq stack frame: [SS] [RSP] [RFLAGS] [CS] [RIP]
    push qword 0x1B ; SS: user data (0x18 | 3)
    push rsi ; RSP: top of 20 MB game slot stack (0x017FFFF0)
    push qword 0x202 ; RFLAGS: IF=1 (bit 9), IOPL=0 (blocks direct port I/O)
    push qword 0x23 ; CS: User Code (0x20 | 3)
    push rdi ; RIP: entry point (0x00400000)
    iretq

; void LoaderExitRing3Asm(uint64_t saved_kernel_rsp, uint64_t result_code)
; restores kernel data segments, RSP, and callee saved registers, then returns.
LoaderExitRing3Asm:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    mov rsp, rdi
    mov rax, rsi

    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    ret

; CPU exception stub for ring 3 fault recovery (#DE, #UD, #GP, #PF)
IsrGameFaultStub:
    cli
    call LoaderHandleCpuFault
.hang:
    hlt
    jmp .hang
