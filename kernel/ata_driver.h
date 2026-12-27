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
#include <stddef.h>
#include <stdbool.h>

#define ATA_SECTOR_SIZE 512

// primary & secondary IDE bus I/O bases
#define ATA_PRIMARY_IO 0x1F0
#define ATA_PRIMARY_CTRL 0x3F6
#define ATA_SECONDARY_IO 0x170
#define ATA_SECONDARY_CTRL 0x376

typedef struct {
    bool present;
    bool lba48_supported;
    uint16_t io_base;
    uint16_t ctrl_base;
    uint8_t slave; // 0 = master, 1 = slave
    uint64_t total_sectors;
} AtaDrive;

/*
detect and initialize the boot ATA drive using BOOT_INFO->boot_drive
(falls back to scanning master/slave if needed)
*/
bool AtaInit(void);

/*
returns a read only pointer to the active ATA drive descriptor
*/
const AtaDrive *AtaGetDriveInfo(void);

/*
read `sector_count` 512 byte sectors starting at `lba` into `dst`
*/
bool AtaReadSectors(uint64_t lba, uint32_t sector_count, void *dst);

/*
write `sector_count` 512 byte sectors from `src` to `lba`
automatically rejects writes inside the protected bootloader/kernel LBA region
*/
bool AtaWriteSectors(uint64_t lba, uint32_t sector_count, const void *src);

/*
read `byte_count` bytes starting at raw disk byte offset `disk_offset` into `dst`
*/
bool AtaReadBytes(uint64_t disk_offset, size_t byte_count, void *dst);

/*
write `byte_count` bytes from `src` to raw disk byte offset `disk_offset`
(performs read modify write on partial edge sectors while protecting the OS region)
*/
bool AtaWriteBytes(uint64_t disk_offset, size_t byte_count, const void *src);