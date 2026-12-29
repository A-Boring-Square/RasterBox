/*
Copyright (c) 2026 A-Boring-Square

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include "syscall.h"
#include "bootinfo.h"
#include "memory.h"

// x86_64 model specific registers for SYSCALL / SYSRET
#define MSR_EFER 0xC0000080U
#define MSR_STAR 0xC0000081U
#define MSR_LSTAR 0xC0000082U
#define MSR_SFMASK 0xC0000084U
#define MSR_GS_BASE 0xC0000101U
#define MSR_KERNEL_GS_BASE 0xC0000102U

#define EFER_SCE_BIT (1ULL << 0) // system Call Extensions enable
#define RFLAGS_IF_BIT (1ULL << 9)  // interrupt Flag (cleared on syscall entry)

typedef struct __attribute__((packed)) {
    uint64_t kernel_rsp; // [gs:0]
    uint64_t user_rsp; // [gs:8]
} SyscallGsData;

extern void SyscallEntryAsm(void);

static SyscallHandler SyscallTable[MAX_SYSCALLS];
static SyscallGsData KernelGsBlock;

static inline uint64_t ReadMsr(uint32_t msr) {
    uint32_t low = 0, high = 0;
    __asm__ volatile ("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32) | low;
}

static inline void WriteMsr(uint32_t msr, uint64_t value) {
    uint32_t low  = (uint32_t)(value & 0xFFFFFFFFULL);
    uint32_t high = (uint32_t)(value >> 32);
    __asm__ volatile ("wrmsr" : : "c"(msr), "a"(low), "d"(high));
}

void SyscallSetKernelStack(uint64_t rsp0) {
    KernelGsBlock.kernel_rsp = rsp0;
    WriteMsr(MSR_GS_BASE, 0);
    WriteMsr(MSR_KERNEL_GS_BASE, (uint64_t)&KernelGsBlock);
}

void SyscallInit(void) {
    MemSet(SyscallTable, 0, sizeof(SyscallTable));
    MemSet(&KernelGsBlock, 0, sizeof(KernelGsBlock));

    // default kernel syscall stack at top of the 50 MB Kernel Arena
    KernelGsBlock.kernel_rsp = 0xFFFFFFFF831FFFF0ULL;

    // enable SYSCALL/SYSRET instructions in IA32_EFER
    uint64_t efer = ReadMsr(MSR_EFER);
    WriteMsr(MSR_EFER, efer | EFER_SCE_BIT);

    // configure IA32_STAR:
    // Bits [47:32] = 0x0008 (kernel CS = 0x08, kernel SS = 0x08 + 8 = 0x10)
    // Bits [63:48] = 0x0010 (user SS = 0x10 + 8 = 0x18, user CS = 0x10 + 16 = 0x20)
    uint64_t star = (0x0010ULL << 48) | (0x0008ULL << 32);
    WriteMsr(MSR_STAR, star);

    // point IA32_LSTAR to SyscallEntryAsm
    WriteMsr(MSR_LSTAR, (uint64_t)SyscallEntryAsm);

    // mask IF (bit 9) on `syscall` entry so SyscallEntryAsm starts with interrupts disabled
    WriteMsr(MSR_SFMASK, RFLAGS_IF_BIT);

    // load IA32_KERNEL_GS_BASE with &KernelGsBlock for `swapgs`
    WriteMsr(MSR_KERNEL_GS_BASE, (uint64_t)&KernelGsBlock);
}

bool RegisterSyscall(uint32_t number, SyscallHandler handler) {
    if (number >= MAX_SYSCALLS || !handler) {
        return false;
    }

    SyscallTable[number] = handler;
    return true;
}

void UnregisterSyscall(uint32_t number) {
    if (number < MAX_SYSCALLS) {
        SyscallTable[number] = NULL;
    }
}

uint64_t SyscallDispatch(
    uint64_t number,
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5
) {
    if (number >= MAX_SYSCALLS || !SyscallTable[number]) {
        return (uint64_t)-1;
    }

    return SyscallTable[number](arg1, arg2, arg3, arg4, arg5);
}

bool SyscallIsValidUserPtr(const void *ptr, size_t len) {
    if (!ptr || len == 0) {
        return false;
    }

    uintptr_t start = (uintptr_t)ptr;
    uintptr_t end = start + len;
    if (end < start) {
        return false;
    }

    uintptr_t code_start = (uintptr_t)BOOT_INFO->game_base;
    uintptr_t code_end = code_start + (uintptr_t)BOOT_INFO->game_size;

    uintptr_t heap_start = (uintptr_t)GAME_HEAP_START;
    uintptr_t heap_end = heap_start + (uintptr_t)GAME_HEAP_SIZE;

    bool in_code_slot = (start >= code_start && end <= code_end);
    bool in_game_heap = (start >= heap_start && end <= heap_end);

    return in_code_slot || in_game_heap;
}

bool SyscallIsValidUserString(const char *str, size_t max_len) {
    if (!str) {
        return false;
    }

    for (size_t i = 0; i < max_len; i++) {
        if (!SyscallIsValidUserPtr(str + i, 1)) {
            return false;
        }
        if (str[i] == '\0') {
            return true;
        }
    }

    return false;
}
