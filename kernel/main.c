#include <stdint.h>
#include <stddef.h>

#include "bootinfo.h"

#include "vga_driver.h"

void kmain(RasterBootInfo *info) {
    (void)info;
    VGAInit();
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
    }
}