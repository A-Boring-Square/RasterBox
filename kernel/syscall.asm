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
global SyscallEntryAsm
extern SyscallDispatch

; x86_64 `syscall` entry point
; On entry from CPU:
;   RCX = user return RIP
;   R11 = user return RFLAGS
;   RAX = syscall number
;   RDI = arg1, RSI = arg2, RDX = arg3, R10 = arg4, R8 = arg5
;   RSP = user RSP (NOTE: CPU does NOT switch RSP automatically on `syscall`)
;   GS.base = swapped via `swapgs` to PerCpuSyscallData
;   ([gs:0] = kernel_rsp, [gs:8] = user_rsp)
SyscallEntryAsm:
    swapgs

    ; save user RSP into [gs:8] and switch to Ring 0 kernel stack [gs:0]
    mov [gs:8], rsp
    mov rsp, [gs:0]

    ; save user return context (RCX = user RIP, R11 = user RFLAGS, [gs:8] = user RSP)
    push qword [gs:8]
    push rcx
    push r11

    ; save callee saved & argument registers
    push rbx
    push rbp
    push rdi
    push rsi
    push rdx
    push r8
    push r9
    push r10
    push r12
    push r13
    push r14
    push r15

    ; re-enable hardware interrupts (PIT timer, PS/2 keyboard/mouse) while in kernel syscall
    sti

    ; Map `syscall` ABI registers to System V C ABI:
    ; uint64_t SyscallDispatch(
    ;     uint64_t num,
    ;     uint64_t a1,
    ;     uint64_t a2,
    ;     uint64_t a3,
    ;     uint64_t a4,
    ;     uint64_t a5
    ; )
    mov r9, r8 ; arg5 -> R9
    mov r8, r10 ; arg4 -> R8
    mov rcx, rdx ; arg3 -> RCX
    mov rdx, rsi ; arg2 -> RDX
    mov rsi, rdi ; arg1 -> RSI
    mov rdi, rax ; num -> RDI

    call SyscallDispatch

    ; disable interrupts before restoring user stack and executing sysretq
    cli

    pop r15
    pop r14
    pop r13
    pop r12
    pop r10
    pop r9
    pop r8
    pop rdx
    pop rsi
    pop rdi
    pop rbp
    pop rbx

    ; restore R11 (user RFLAGS), RCX (user RIP), and user RSP
    pop r11
    pop rcx
    pop rsp

    swapgs
    o64 sysret