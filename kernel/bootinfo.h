#pragma once

#include <stdint.h>

// BootInfo Contract (Matches Stage 2 at 0xFFFFFFFF835F0000)
typedef struct __attribute__((packed)) {
    uint64_t vga_addr; // 0xFFFFFFFF832A0000 (Higher-half Mode 13h VRAM)
    uint32_t width; // 320
    uint32_t height; // 200
    uint32_t pitch; // 320
    uint32_t bpp; // 8
    uint64_t game_base; // 0x0000000000400000 (20 MB Game Slot)
    uint64_t game_size; // 0x0000000001400000
    uint64_t kernel_phys_base; // 0x0000000002000000
    uint64_t kernel_size; // 0x0000000003200000 (50 MB)
    uint32_t boot_drive; // BIOS boot drive ID
    uint32_t reserved;
} RasterBootInfo;
