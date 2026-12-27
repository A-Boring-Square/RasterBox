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
#pragma once

#include <stdint.h>



#define BOOT_INFO_VIRT_ADDR 0xFFFFFFFF835F0000ULL

#define KERNEL_PHYS_BASE_DEFAULT 0x0000000002000000ULL
#define KERNEL_VIRT_BASE_DEFAULT 0xFFFFFFFF80000000ULL
#define DISK_KERNEL_START_LBA 17ULL

typedef struct __attribute__((packed)) {
    uint64_t vga_addr; // 0xFFFFFFFF832A0000 (higher half mode 13h VRAM)
    uint32_t width; // 320
    uint32_t height; // 200
    uint32_t pitch; // 320
    uint32_t bpp; // 8
    uint64_t game_base; // 0x0000000000400000 (20 MB Game Slot)
    uint64_t game_size; // 0x0000000001400000
    uint64_t kernel_phys_base; // 0x0000000002000000
    uint64_t kernel_size; // 0x0000000003200000 (50 MB)
    uint32_t boot_drive; // BIOS boot drive ID
    uint32_t kernel_sectors; // number of disk sectors the kernel takes up
} RasterBootInfo;

#define KERNEL_PHYS_TO_VIRT(phys) \
    (((uint64_t)(phys) - KERNEL_PHYS_BASE_DEFAULT) + KERNEL_VIRT_BASE_DEFAULT)

#define KERNEL_VIRT_TO_PHYS(virt) \
    (((uint64_t)(virt) - KERNEL_VIRT_BASE_DEFAULT) + KERNEL_PHYS_BASE_DEFAULT)

// global read only pointer available to any kernel file
#define BOOT_INFO ((const RasterBootInfo*)BOOT_INFO_VIRT_ADDR)

static inline uint64_t DiskGetFirstFreeLba(void) {
    return DISK_KERNEL_START_LBA + (uint64_t)BOOT_INFO->kernel_sectors;
}