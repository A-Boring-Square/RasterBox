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

#include "loader.h"
#include "bootinfo.h"
#include "fs.h"
#include "gdt.h"
#include "idt.h"
#include "syscall.h"
#include "vga_driver.h"
#include "keyboard.h"
#include "mouse.h"
#include "memory.h"
#include "panic.h"



extern uint64_t LoaderEnterRing3Asm(
    uint64_t entry_rip,
    uint64_t user_rsp,
    uint64_t *saved_rsp_out
);
extern void LoaderExitRing3Asm(uint64_t saved_kernel_rsp, uint64_t result_code);
extern void IsrGameFaultStub(void);

static volatile bool GameActive = false;
static uint64_t SavedKernelRsp = 0;
static volatile int ActiveExitCode = 0;

void LoaderHandleCpuFault(void) {
    if (GameActive) {
        LoaderAbortActiveGame(LOADER_RESULT_FAULTED, -1);
    }
    KernelPanic("KERNEL CPU EXCEPTION");
}

void LoaderInit(void) {
    GameActive = false;
    SavedKernelRsp = 0;
    ActiveExitCode = 0;

    // intercept common CPU fault vectors so a buggy game returns to the shell
    // instead of bringing down the whole system
    IdtSetGate(
        0,
        (void *)IsrGameFaultStub,
        IDT_GATE_INTERRUPT
    ); // #DE divide by zero
    IdtSetGate(
        6,
        (void *)IsrGameFaultStub,
        IDT_GATE_INTERRUPT
    ); // #UD invalid Opcode
    IdtSetGate(13,
        (void *)IsrGameFaultStub,
        IDT_GATE_INTERRUPT
    ); // #GP general protection fault
    IdtSetGate(
        14,
        (void *)IsrGameFaultStub,
        IDT_GATE_INTERRUPT
    ); // #PF page fault
}

bool LoaderIsGameRunning(void) {
    return GameActive;
}

void LoaderAbortActiveGame(LoaderResult reason, int exit_code) {
    if (!GameActive) {
        return;
    }

    GameActive = false;
    ActiveExitCode = exit_code;

    // re enable hardware interrupts before unwinding back into the shell loop
    __asm__ volatile ("sti");
    LoaderExitRing3Asm(SavedKernelRsp, (uint64_t)reason);
}

LoaderResult LoaderRunGame(int *out_exit_code) {
    // Flush stale keyboard/mouse events before handing control to the game
    KeyboardClearState();
    MouseClearState();

    // point TSS.RSP0 to a clean stack location inside the kernel arena so ring 3
    // interrupts (PIT timer, PS/2 keyboard/mouse, syscalls) don't clobber our saved frame
    uint64_t current_rsp = 0;
    __asm__ volatile ("mov %%rsp, %0" : "=r"(current_rsp));
    uint64_t kstack = (current_rsp - 512ULL) & ~0xFULL;
    GdtSetKernelStack(kstack);
    SyscallSetKernelStack(kstack);

    uint64_t entry_rip = BOOT_INFO->game_base;
    uint64_t user_rsp  = BOOT_INFO->game_base + BOOT_INFO->game_size - 16ULL;

    GameActive = true;
    ActiveExitCode = 0;

    LoaderResult result = (LoaderResult)LoaderEnterRing3Asm(
        entry_rip,
        user_rsp,
        &SavedKernelRsp
    );

    GameActive = false;

    // restore clean shell environment after game finishes or faults
    VGAResetSystemPalette();
    VGAResetSystemFont();
    GameHeapReset();
    KeyboardClearState();
    MouseClearState();

    if (out_exit_code) {
        *out_exit_code = ActiveExitCode;
    }

    return result;
}
