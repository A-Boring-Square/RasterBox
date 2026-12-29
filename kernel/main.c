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

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "bootinfo.h"
#include "loader.h"
#include "mouse.h"
#include "user_lib.h"
#include "vga_driver.h"
#include "memory.h"
#include "panic.h"
#include "gdt.h"
#include "idt.h"
#include "timer.h"
#include "keyboard.h"
#include "ata_driver.h"
#include "fs.h"
#include "shell.h"
#include "loader.h"

void kmain(void) {
    // run heap self test first before initializing any hardware drivers
    int failed_step = 0;
    if (!HeapSelfTest(&failed_step)) {
        char msg[32] = "Heap self test failed (STEP 0)";
        msg[28] = (char)('0' + failed_step);
        KernelPanic(msg);
    }

    // initialize GDT, IDT, PIT timer, PS/2 keyboard,
    // game loader and VGA mode X
    GdtInit();
    IdtInit();
    LoaderInit();
    TimerInit();
    KeyboardInit();
    MouseInit();
    VGAInit();
    UserLibInit();

    // enable hardware interrupts now that GDT, IDT, IRQ0, and IRQ1 are ready
    __asm__ volatile ("sti");

    VGAClear(VGA_DRIVER_SYSTEM_COLOR_BLACK);
    VGADrawTextCentered(
        VGA_DISPLAY_CENTER_WIDTH,
        VGA_DISPLAY_CENTER_HEIGHT,
        "Heap self test succeeded",
        VGA_DRIVER_SYSTEM_COLOR_GREEN,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );
    VGAFlip();
    TimerSleepMs(1500);

    // initialize ATA PIO disk and mount RasterBoxFS metadata table
    if (!AtaInit()) {
        KernelPanic("ATA disk init failed");
    }

    if (!FsInit()) {
        KernelPanic("RasterBoxFS mount failed");
    }

    VGAClear(VGA_DRIVER_SYSTEM_COLOR_BLACK);

    VGAFlip();

    StartGraphicalShell();

    KernelPanic("The graphics shell has crashed");
}
