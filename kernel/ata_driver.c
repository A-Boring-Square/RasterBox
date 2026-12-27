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
#include "ata_driver.h"
#include "bootinfo.h"
#include "port_io.h"
#include "memory.h"



// ATA register offsets
#define ATA_REG_DATA 0x00
#define ATA_REG_ERROR 0x01
#define ATA_REG_SECCOUNT0 0x02
#define ATA_REG_LBA0 0x03
#define ATA_REG_LBA1 0x04
#define ATA_REG_LBA2 0x05
#define ATA_REG_HDDEVSEL 0x06
#define ATA_REG_COMMAND 0x07
#define ATA_REG_STATUS 0x07

// ATA PIO commands
#define ATA_CMD_READ_PIO 0x20
#define ATA_CMD_READ_PIO_EXT 0x24
#define ATA_CMD_WRITE_PIO 0x30
#define ATA_CMD_WRITE_PIO_EXT 0x34
#define ATA_CMD_CACHE_FLUSH 0xE7
#define ATA_CMD_IDENTIFY 0xEC

// ATA status register bits
#define ATA_SR_BSY 0x80
#define ATA_SR_DRDY 0x40
#define ATA_SR_DF 0x20
#define ATA_SR_DRQ 0x08
#define ATA_SR_ERR 0x01

static AtaDrive ActiveDrive;

static inline void InswBuffer(uint16_t port, void *addr, size_t word_count) {
    __asm__ volatile ("rep insw" : "+D"(addr), "+c"(word_count) : "d"(port) : "memory");
}

static inline void OutswBuffer(uint16_t port, const void *addr, size_t word_count) {
    __asm__ volatile ("rep outsw" : "+S"(addr), "+c"(word_count) : "d"(port) : "memory");
}

static inline uint64_t DiskGetFirstFreeLba(void) {
    return DISK_KERNEL_START_LBA + (uint64_t)BOOT_INFO->kernel_sectors;
}

static void AtaIoWait(uint16_t ctrl_base) {
    inb(ctrl_base);
    inb(ctrl_base);
    inb(ctrl_base);
    inb(ctrl_base);
}

static bool AtaPoll(uint16_t io_base, uint16_t ctrl_base, bool wait_drq) {
    AtaIoWait(ctrl_base);

    while (inb(io_base + ATA_REG_STATUS) & ATA_SR_BSY);

    uint8_t status = inb(io_base + ATA_REG_STATUS);

    if (status & (ATA_SR_ERR | ATA_SR_DF)) {
        return false;
    }

    if (wait_drq) {
        while (!((status = inb(io_base + ATA_REG_STATUS)) & ATA_SR_DRQ)) {
            if (status & (ATA_SR_ERR | ATA_SR_DF)) {
                return false;
            }
        }
    }

    return true;
}

static bool AtaIdentify(AtaDrive *drv) {
    outb(drv->io_base + ATA_REG_HDDEVSEL, (uint8_t)(0xA0 | (drv->slave << 4)));
    AtaIoWait(drv->ctrl_base);

    outb(drv->io_base + ATA_REG_SECCOUNT0, 0);
    outb(drv->io_base + ATA_REG_LBA0, 0);
    outb(drv->io_base + ATA_REG_LBA1, 0);
    outb(drv->io_base + ATA_REG_LBA2, 0);
    outb(drv->io_base + ATA_REG_COMMAND, ATA_CMD_IDENTIFY);

    uint8_t status = inb(drv->io_base + ATA_REG_STATUS);

    if (status == 0 || status == 0xFF) {
        return false;
    }

    while (inb(drv->io_base + ATA_REG_STATUS) & ATA_SR_BSY);

    if (
        inb(drv->io_base + ATA_REG_LBA1) != 0 ||
        inb(drv->io_base + ATA_REG_LBA2) != 0
    ) {
        return false;
    }

    if (!AtaPoll(drv->io_base, drv->ctrl_base, true)) {
        return false;
    }

    uint16_t id_data[256];
    InswBuffer(drv->io_base + ATA_REG_DATA, id_data, 256);

    drv->lba48_supported = (id_data[83] & (1u << 10)) != 0;

    uint64_t lba48 = ((uint64_t)id_data[103] << 48) |
    ((uint64_t)id_data[102] << 32) |
    ((uint64_t)id_data[101] << 16) |
    ((uint64_t)id_data[100]);

    uint32_t lba28 = ((uint32_t)id_data[61] << 16) | id_data[60];

    drv->total_sectors = (drv->lba48_supported && lba48 > 0) ? lba48 : (uint64_t)lba28;
    drv->present = (drv->total_sectors > 0);
    return drv->present;
}

bool AtaInit(void) {
    MemSet(&ActiveDrive, 0, sizeof(ActiveDrive));

    static const struct {
        uint16_t io;
        uint16_t ctrl;
        uint8_t slave;
    } slots[4] = {
        { ATA_PRIMARY_IO, ATA_PRIMARY_CTRL, 0 },
        { ATA_PRIMARY_IO, ATA_PRIMARY_CTRL, 1 },
        { ATA_SECONDARY_IO, ATA_SECONDARY_CTRL, 0 },
        { ATA_SECONDARY_IO, ATA_SECONDARY_CTRL, 1 },
    };

    uint32_t boot_id = BOOT_INFO->boot_drive;
    uint8_t preferred = (boot_id >= 0x80) ? (uint8_t)(boot_id - 0x80) : 0;

    if (preferred < 4) {
        ActiveDrive.io_base = slots[preferred].io;
        ActiveDrive.ctrl_base = slots[preferred].ctrl;
        ActiveDrive.slave = slots[preferred].slave;

        if (AtaIdentify(&ActiveDrive)) {
            return true;
        }
    }

    for (int i = 0; i < 4; i++) {
        ActiveDrive.io_base = slots[i].io;
        ActiveDrive.ctrl_base = slots[i].ctrl;
        ActiveDrive.slave = slots[i].slave;

        if (AtaIdentify(&ActiveDrive)) {
            return true;
        }
    }

    return false;
}

const AtaDrive *AtaGetDriveInfo(void) {
    return &ActiveDrive;
}

static bool AtaReadChunk(uint64_t lba, uint16_t count, uint8_t *dst) {
    bool use_48 = (lba + count > 0x0FFFFFFFULL) && ActiveDrive.lba48_supported;

    if (use_48) {
        outb(
            ActiveDrive.io_base + ATA_REG_HDDEVSEL,
            (uint8_t)(0x40 | (ActiveDrive.slave << 4))
        );
        AtaIoWait(ActiveDrive.ctrl_base);

        outb(ActiveDrive.io_base + ATA_REG_SECCOUNT0, (uint8_t)((count >> 8) & 0xFF));
        outb(ActiveDrive.io_base + ATA_REG_LBA0, (uint8_t)((lba >> 24) & 0xFF));
        outb(ActiveDrive.io_base + ATA_REG_LBA1, (uint8_t)((lba >> 32) & 0xFF));
        outb(ActiveDrive.io_base + ATA_REG_LBA2, (uint8_t)((lba >> 40) & 0xFF));

        outb(ActiveDrive.io_base + ATA_REG_SECCOUNT0, (uint8_t)(count & 0xFF));
        outb(ActiveDrive.io_base + ATA_REG_LBA0, (uint8_t)(lba & 0xFF));
        outb(ActiveDrive.io_base + ATA_REG_LBA1, (uint8_t)((lba >> 8) & 0xFF));
        outb(ActiveDrive.io_base + ATA_REG_LBA2, (uint8_t)((lba >> 16) & 0xFF));

        outb(ActiveDrive.io_base + ATA_REG_COMMAND, ATA_CMD_READ_PIO_EXT);
    }
    
    else {
        outb(
            ActiveDrive.io_base + ATA_REG_HDDEVSEL,
            (uint8_t)(0xE0 | (ActiveDrive.slave << 4) | (((uint32_t)lba >> 24) & 0x0F))
        );
        AtaIoWait(ActiveDrive.ctrl_base);

        outb(ActiveDrive.io_base + ATA_REG_SECCOUNT0, (uint8_t)count);
        outb(ActiveDrive.io_base + ATA_REG_LBA0, (uint8_t)(lba & 0xFF));
        outb(ActiveDrive.io_base + ATA_REG_LBA1, (uint8_t)((lba >> 8) & 0xFF));
        outb(ActiveDrive.io_base + ATA_REG_LBA2, (uint8_t)((lba >> 16) & 0xFF));

        outb(ActiveDrive.io_base + ATA_REG_COMMAND, ATA_CMD_READ_PIO);
    }

    for (uint16_t s = 0; s < count; s++) {
        if (
            !AtaPoll(
                ActiveDrive.io_base,
                ActiveDrive.ctrl_base,
                true
            )
        ) {
            return false;
        }

        InswBuffer(
            ActiveDrive.io_base + ATA_REG_DATA,
            dst + (s * ATA_SECTOR_SIZE),
            256
        );
    }

    return true;
}

bool AtaReadSectors(uint64_t lba, uint32_t sector_count, void *dst) {
    if (!ActiveDrive.present || !dst || sector_count == 0) {
        return false;
    }

    if (lba + sector_count > ActiveDrive.total_sectors) {
        return false;
    }

    uint8_t *out = (uint8_t*)dst;

    while (sector_count > 0) {
        uint16_t chunk = (sector_count > 128) ? 128 : (uint16_t)sector_count;

        if (!AtaReadChunk(lba, chunk, out)) {
            return false;
        }

        lba += chunk;
        sector_count -= chunk;
        out += (size_t)chunk * ATA_SECTOR_SIZE;
    }

    return true;
}

bool AtaWriteSectors(uint64_t lba, uint32_t sector_count, const void *src) {
    if (!ActiveDrive.present || !src || sector_count == 0) {
        return false;
    }

    // protect bootloader (0..16) and kernel (17..17+kernel_sectors-1)
    if (lba < DiskGetFirstFreeLba()) {
        return false;
    }

    if (lba + sector_count > ActiveDrive.total_sectors) {
        return false;
    }

    const uint8_t *in = (const uint8_t*)src;

    while (sector_count > 0) {
        uint16_t count = (sector_count > 128) ? 128 : (uint16_t)sector_count;
        bool use_48 = (lba + count > 0x0FFFFFFFULL) && ActiveDrive.lba48_supported;

        if (use_48) {
            outb(
                ActiveDrive.io_base + ATA_REG_HDDEVSEL,
                (uint8_t)(0x40 | (ActiveDrive.slave << 4))
            );
            AtaIoWait(ActiveDrive.ctrl_base);

            outb(
                ActiveDrive.io_base + ATA_REG_SECCOUNT0,
                (uint8_t)((count >> 8) & 0xFF)
            );
            outb(ActiveDrive.io_base + ATA_REG_LBA0, (uint8_t)((lba >> 24) & 0xFF));
            outb(ActiveDrive.io_base + ATA_REG_LBA1, (uint8_t)((lba >> 32) & 0xFF));
            outb(ActiveDrive.io_base + ATA_REG_LBA2, (uint8_t)((lba >> 40) & 0xFF));

            outb(ActiveDrive.io_base + ATA_REG_SECCOUNT0, (uint8_t)(count & 0xFF));
            outb(ActiveDrive.io_base + ATA_REG_LBA0, (uint8_t)(lba & 0xFF));
            outb(ActiveDrive.io_base + ATA_REG_LBA1, (uint8_t)((lba >> 8) & 0xFF));
            outb(ActiveDrive.io_base + ATA_REG_LBA2, (uint8_t)((lba >> 16) & 0xFF));

            outb(ActiveDrive.io_base + ATA_REG_COMMAND, ATA_CMD_WRITE_PIO_EXT);
        }

        else {
            outb(
                ActiveDrive.io_base + ATA_REG_HDDEVSEL,
                (uint8_t)(
                    0xE0 | (ActiveDrive.slave << 4) | (((uint32_t)lba >> 24) & 0x0F)
                )
            );
            AtaIoWait(ActiveDrive.ctrl_base);

            outb(ActiveDrive.io_base + ATA_REG_SECCOUNT0, (uint8_t)count);
            outb(ActiveDrive.io_base + ATA_REG_LBA0, (uint8_t)(lba & 0xFF));
            outb(ActiveDrive.io_base + ATA_REG_LBA1, (uint8_t)((lba >> 8) & 0xFF));
            outb(ActiveDrive.io_base + ATA_REG_LBA2, (uint8_t)((lba >> 16) & 0xFF));

            outb(ActiveDrive.io_base + ATA_REG_COMMAND, ATA_CMD_WRITE_PIO);
        }

        for (uint16_t s = 0; s < count; s++) {
            if (
                !AtaPoll(
                    ActiveDrive.io_base,
                    ActiveDrive.ctrl_base,
                    true
                )
            ) {
                return false;
            }

            OutswBuffer(
                ActiveDrive.io_base + ATA_REG_DATA,
                in + (s * ATA_SECTOR_SIZE),
                256
            );
        }

        outb(ActiveDrive.io_base + ATA_REG_COMMAND, ATA_CMD_CACHE_FLUSH);
        AtaPoll(ActiveDrive.io_base, ActiveDrive.ctrl_base, false);

        lba += count;
        sector_count -= count;
        in += (size_t)count * ATA_SECTOR_SIZE;
    }

    return true;
}

bool AtaReadBytes(uint64_t disk_offset, size_t byte_count, void *dst) {
    if (!ActiveDrive.present || !dst || byte_count == 0) {
        return false;
    }

    uint8_t *out = (uint8_t*)dst;
    uint8_t sector_buf[ATA_SECTOR_SIZE];

    uint64_t lba = disk_offset / ATA_SECTOR_SIZE;
    size_t offset_in_sector = (size_t)(disk_offset % ATA_SECTOR_SIZE);

    // handle unaligned leading bytes
    if (offset_in_sector > 0) {
        if (!AtaReadSectors(lba, 1, sector_buf)) {
            return false;
        }

        size_t copy_len = ATA_SECTOR_SIZE - offset_in_sector;

        if (copy_len > byte_count) {
            copy_len = byte_count;
        }

        MemCopy(out, sector_buf + offset_in_sector, copy_len);
        out += copy_len;
        byte_count -= copy_len;
        lba++;
    }

    // read full aligned sectors directly into `out`
    uint32_t full_sectors = (uint32_t)(byte_count / ATA_SECTOR_SIZE);

    if (full_sectors > 0) {
        if (!AtaReadSectors(lba, full_sectors, out)) {
            return false;
        }

        size_t bytes_read = (size_t)full_sectors * ATA_SECTOR_SIZE;
        out += bytes_read;
        byte_count -= bytes_read;
        lba += full_sectors;
    }

    // handle trailing partial sector
    if (byte_count > 0) {
        if (!AtaReadSectors(lba, 1, sector_buf)) {
            return false;
        }

        MemCopy(out, sector_buf, byte_count);
    }

    return true;
}

bool AtaWriteBytes(uint64_t disk_offset, size_t byte_count, const void *src) {
    if (!ActiveDrive.present || !src || byte_count == 0) {
        return false;
    }

    const uint8_t *in = (const uint8_t*)src;
    uint8_t sector_buf[ATA_SECTOR_SIZE];

    uint64_t lba = disk_offset / ATA_SECTOR_SIZE;
    size_t offset_in_sector = (size_t)(disk_offset % ATA_SECTOR_SIZE);

    // read modify write unaligned leading sector
    if (offset_in_sector > 0) {
        if (!AtaReadSectors(lba, 1, sector_buf)) {
            return false;
        }
        size_t copy_len = ATA_SECTOR_SIZE - offset_in_sector;

        if (copy_len > byte_count) {
            copy_len = byte_count;
        }

        MemCopy(sector_buf + offset_in_sector, in, copy_len);

        if (!AtaWriteSectors(lba, 1, sector_buf)) {
            return false;
        }

        in += copy_len;
        byte_count -= copy_len;
        lba++;
    }

    // write full aligned sectors directly
    uint32_t full_sectors = (uint32_t)(byte_count / ATA_SECTOR_SIZE);
    if (full_sectors > 0) {
        if (!AtaWriteSectors(lba, full_sectors, in)) {
            return false;
        }

        size_t bytes_written = (size_t)full_sectors * ATA_SECTOR_SIZE;
        in += bytes_written;
        byte_count -= bytes_written;
        lba += full_sectors;
    }

    // read modify write trailing partial sector
    if (byte_count > 0) {
        if (!AtaReadSectors(lba, 1, sector_buf)) {
            return false;
        }

        MemCopy(sector_buf, in, byte_count);

        if (!AtaWriteSectors(lba, 1, sector_buf)) {
            return false;
        }
    }

    return true;
}