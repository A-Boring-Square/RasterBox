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
#include "fs.h"
#include "bootinfo.h"
#include "ata_driver.h"
#include "memory.h"

static bool FsMounted = false;
static uint64_t MetadataStartLba = 0;
static uint64_t GamesStartLba = 0;
static uint32_t InstalledGameCount = 0;
static RasterMetaEntry MetaTable[RASTERBOXFS_MAX_GAMES];

// active loaded cartridge state (used for raw asset & save block syscalls)
static bool HasActiveGame = false;
static uint64_t ActiveBlockBaseLba = 0;
static RasterGameBlockHeader ActiveBlockHeader;

bool FsInit(void) {
    FsMounted = false;
    HasActiveGame = false;
    InstalledGameCount = 0;
    MemSet(MetaTable, 0, sizeof(MetaTable));

    MetadataStartLba = DiskGetFirstFreeLba();

    RasterMetadataHeader header;
    if (!AtaReadSectors(MetadataStartLba, 1, &header)) {
        return false;
    }

    if (header.magic != RASTERBOXFS_META_MAGIC || header.version != RASTERBOXFS_VERSION) {
        return false;
    }

    if (header.game_count > RASTERBOXFS_MAX_GAMES) {
        return false;
    }

    uint32_t entry_sectors = (uint32_t)(
        (sizeof(MetaTable) + ATA_SECTOR_SIZE - 1) / ATA_SECTOR_SIZE
    );

    if (
        !AtaReadSectors(MetadataStartLba + 1, entry_sectors, MetaTable)
    ) {
        return false;
    }

    for (uint32_t i = 0; i < header.game_count; i++) {
        MetaTable[i].title[RASTERBOXFS_TITLE_LEN - 1] = '\0';
        MetaTable[i].author[RASTERBOXFS_AUTHOR_LEN - 1] = '\0';
    }

    InstalledGameCount = header.game_count;
    GamesStartLba = MetadataStartLba + header.metadata_sectors;
    FsMounted = true;
    return true;
}

uint32_t FsGetGameCount(void) {
    return FsMounted ? InstalledGameCount : 0;
}

const RasterMetaEntry *FsGetMetaEntry(uint32_t index) {
    if (!FsMounted || index >= InstalledGameCount) {
        return NULL;
    }

    return &MetaTable[index];
}

bool FsReadGameBlockHeader(uint32_t index, RasterGameBlockHeader *out_header) {
    const RasterMetaEntry *meta = FsGetMetaEntry(index);

    if (!meta || !out_header) {
        return false;
    }

    uint64_t block_lba = GamesStartLba + (uint64_t)meta->start_lba;

    if (!AtaReadSectors(block_lba, 1, out_header)) {
        return false;
    }

    return (out_header->magic == RASTERBOXFS_CART_MAGIC);
}

bool FsLoadGame(uint32_t index, RasterGameBlockHeader *out_header) {
    const RasterMetaEntry *meta = FsGetMetaEntry(index);

    if (!meta) {
        return false;
    }

    uint64_t block_lba = GamesStartLba + (uint64_t)meta->start_lba;
    RasterGameBlockHeader blk;

    if (
        !AtaReadSectors(block_lba, 1, &blk) ||
        blk.magic != RASTERBOXFS_CART_MAGIC
    ) {
        return false;
    }

    if (blk.code_bytes == 0 || blk.code_bytes > BOOT_INFO->game_size) {
        return false;
    }

    // wipe 20 MB game slot & reset 16 MB game heap
    void *game_slot = (void *)(uintptr_t)BOOT_INFO->game_base;
    MemSet(game_slot, 0, (size_t)BOOT_INFO->game_size);
    GameHeapReset();

    // load game.bin starting at block_lba + 1 (immediately after the 512B block header)
    if (!AtaReadSectors(block_lba + 1, blk.code_sectors, game_slot)) {
        HasActiveGame = false;
        return false;
    }

    HasActiveGame = true;
    ActiveBlockBaseLba = block_lba;
    MemCopy(&ActiveBlockHeader, &blk, sizeof(RasterGameBlockHeader));

    if (out_header) {
        MemCopy(out_header, &blk, sizeof(RasterGameBlockHeader));
    }

    return true;
}

size_t FsGetActiveGameAssetSize(void) {
    if (!HasActiveGame) {
        return 0;
    }
    return (size_t)ActiveBlockHeader.asset_bytes;
}

size_t FsGetActiveGameSaveSize(void) {
    if (!HasActiveGame) {
        return 0;
    }

    return (size_t)ActiveBlockHeader.save_sectors * ATA_SECTOR_SIZE;
}

bool FsReadActiveGameAssets(size_t asset_offset, size_t byte_count, void *dst) {
    if (!HasActiveGame || !dst || byte_count == 0) {
        return false;
    }

    size_t max_asset_bytes = (size_t)ActiveBlockHeader.asset_bytes;

    if (asset_offset > max_asset_bytes || byte_count > max_asset_bytes - asset_offset) {
        return false;
    }

    uint64_t assets_start_lba = ActiveBlockBaseLba + 1ULL + \
    (uint64_t)ActiveBlockHeader.code_sectors;

    uint64_t disk_byte_offset = (assets_start_lba * ATA_SECTOR_SIZE) + asset_offset;

    return AtaReadBytes(disk_byte_offset, byte_count, dst);
}

bool FsReadActiveGameSave(size_t save_offset, size_t byte_count, void *dst) {
    if (!HasActiveGame || !dst || byte_count == 0) {
        return false;
    }

    size_t max_save_bytes = (size_t)ActiveBlockHeader.save_sectors * ATA_SECTOR_SIZE;

    if (save_offset > max_save_bytes || byte_count > max_save_bytes - save_offset) {
        return false;
    }

    uint64_t save_start_lba = ActiveBlockBaseLba + 1ULL +
    (uint64_t)ActiveBlockHeader.code_sectors +
    (uint64_t)ActiveBlockHeader.asset_sectors;

    uint64_t disk_byte_offset = (save_start_lba * ATA_SECTOR_SIZE) + save_offset;
    return AtaReadBytes(disk_byte_offset, byte_count, dst);
}

bool FsWriteActiveGameSave(size_t save_offset, size_t byte_count, const void *src) {
    if (!HasActiveGame || !src || byte_count == 0) {
        return false;
    }

    size_t max_save_bytes = (size_t)ActiveBlockHeader.save_sectors * ATA_SECTOR_SIZE;

    if (save_offset > max_save_bytes || byte_count > max_save_bytes - save_offset) {
        return false;
    }

    uint64_t save_start_lba = ActiveBlockBaseLba + 1ULL +
    (uint64_t)ActiveBlockHeader.code_sectors +
    (uint64_t)ActiveBlockHeader.asset_sectors;

    uint64_t disk_byte_offset = (save_start_lba * ATA_SECTOR_SIZE) + save_offset;
    return AtaWriteBytes(disk_byte_offset, byte_count, src);
}
