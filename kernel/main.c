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
#include "vga_driver.h"
#include "memory.h"
#include "panic.h"
#include "timer.h"
#include "gdt.h"
#include "ata_driver.h"

void kmain(void) {
    GdtInit();
    VGAInit();
    VGAClear(VGA_DRIVER_SYSTEM_COLOR_BLACK);
    TimerInit();

    int failed_step = 0;

    if (!HeapSelfTest(&failed_step)) {
        char msg[32] = "HEAP SELF TEST FAILED (STEP 0)";
        msg[28] = (char)('0' + failed_step);
        KernelPanic(msg);
    }
    else {
        VGADrawTextCentered(
            VGA_DISPLAY_CENTER_WIDTH,
            VGA_DISPLAY_CENTER_HEIGHT,
            "Heap self test succeeded",
            VGA_DRIVER_SYSTEM_COLOR_GREEN,
            VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
        );
        VGAFlip();
        TimerSleepMs(1500);
    }

    if (!AtaInit()) {
        char msg[21] = "ATA DISK INIT FAILED";
        KernelPanic(msg);
    }

    VGAClear(VGA_DRIVER_SYSTEM_COLOR_BLACK);
    VGADrawTextCentered(
        VGA_DISPLAY_CENTER_WIDTH,
        VGA_DISPLAY_CENTER_HEIGHT,
        "Hello, World!",
        VGA_DRIVER_SYSTEM_COLOR_WHITE,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );

    VGAFlip();

    while (1) {
        __asm__ volatile ("hlt");
    }
}
