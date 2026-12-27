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

#include "panic.h"
#include "vga_driver.h"



noreturn void KernelPanic(const char *msg) {
    // disable hardware interrupts immediately so nothing preempts the panic screen
    __asm__ volatile ("cli");

    // re initialize VGA mode X & system palette in case a game or driver altered them
    VGAInit();
    VGAClear(VGA_DRIVER_SYSTEM_COLOR_BLACK);

    VGADrawRect(
        6,
        6,
        VGA_WIDTH - 12,
        2,
        VGA_DRIVER_SYSTEM_COLOR_RED
    );

    VGADrawRect(
        6,
        VGA_HEIGHT - 8,
        VGA_WIDTH - 12,
        2,
        VGA_DRIVER_SYSTEM_COLOR_RED
    );

    VGADrawRect(
        6,
        6,
        2,
        VGA_HEIGHT - 12,
        VGA_DRIVER_SYSTEM_COLOR_RED
    );

    VGADrawRect(
        VGA_WIDTH - 8,
        6,
        2,
        VGA_HEIGHT - 12,
        VGA_DRIVER_SYSTEM_COLOR_RED
    );

    VGADrawTextCentered(
        VGA_DISPLAY_CENTER_WIDTH,
        VGA_DISPLAY_CENTER_HEIGHT - 20,
        "RASTERBOX KERNEL PANIC",
        VGA_DRIVER_SYSTEM_COLOR_RED,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );

    VGADrawTextCentered(
        VGA_DISPLAY_CENTER_WIDTH, VGA_DISPLAY_CENTER_HEIGHT + 4,
        msg ? msg : "UNKNOWN FATAL ERROR",
        VGA_DRIVER_SYSTEM_COLOR_WHITE,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT);

    VGADrawTextCentered(VGA_DISPLAY_CENTER_WIDTH, VGA_HEIGHT - 24,
        "SYSTEM HALTED",
        VGA_DRIVER_SYSTEM_COLOR_GOLD,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT);

    VGAFlip();

    while (1) {
        __asm__ volatile ("cli; hlt");
    }
}