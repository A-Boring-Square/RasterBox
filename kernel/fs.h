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

#define RASTERBOXFS_META_MAGIC 0x4D474252U // "RBGM" (Metadata Table)
#define RASTERBOXFS_CART_MAGIC 0x54524352U // "RCRT" (Game Block Cartridge Header)
#define RASTERBOXFS_VERSION 1
#define RASTERBOXFS_MAX_GAMES 64
#define RASTERBOXFS_TITLE_LEN 32
#define RASTERBOXFS_AUTHOR_LEN 28

// 64 byte metadata Entry: stores only the game's name and starting LBA
typedef struct __attribute__((packed)) {
    char title[RASTERBOXFS_TITLE_LEN]; // display title in arcade menu
    char author[RASTERBOXFS_AUTHOR_LEN]; // creator name
    uint32_t start_lba; // LBA offset relative to GAMES region start
} RasterMetaEntry;

// 512-byte Metadata Table Header at LBA = DiskGetFirstFreeLba()
typedef struct __attribute__((packed)) {
    uint32_t magic; // RASTERBOXFS_META_MAGIC ("RBGM")
    uint32_t version; // RASTERBOXFS_VERSION
    uint32_t game_count; // number of games in metadata table
    uint32_t metadata_sectors; // sectors occupied by METADATA region
    uint8_t reserved[496];
} RasterMetadataHeader;

// 512 byte header at the start of each Game Block inside the GAMES region
typedef struct __attribute__((packed)) {
    uint32_t magic; // RASTERBOXFS_CART_MAGIC ("RCRT")
    uint32_t code_bytes; // exact size of flat game.bin code
    uint32_t code_sectors; // padded 512B sectors for game.bin
    uint32_t asset_bytes; // exact size of game defined asset blob
    uint32_t asset_sectors; // padded 512B sectors for asset blob
    uint32_t save_sectors; // reserved writable 512B sectors for game-defined save data
    uint8_t  reserved[488];
} RasterGameBlockHeader;

/*
mount the METADATA region right after the kernel on disk
*/
bool FsInit(void);

/*
returns the number of installed games in METADATA
*/
uint32_t FsGetGameCount(void);

/*
returns a read-only pointer to the metadata entry for `index`, or NULL
*/
const RasterMetaEntry *FsGetMetaEntry(uint32_t index);

/*
read the 512 byte cartridge header for game `index` into `out_header`
*/
bool FsReadGameBlockHeader(uint32_t index, RasterGameBlockHeader *out_header);

/*
load game `index` into 0x00400000 and reset the 16 MB game heap
also populates `out_header` if non-NULL
*/
bool FsLoadGame(uint32_t index, RasterGameBlockHeader *out_header);

/*
returns the total byte size of the active game's raw asset block (0 if none)
*/
size_t FsGetActiveGameAssetSize(void);

/*
returns the total byte capacity of the active game's reserved save block (save_sectors * 512)
*/
size_t FsGetActiveGameSaveSize(void);

/*
read `byte_count` raw bytes from the active game's asset block (at `asset_offset`) into `dst`
game defines its own layout inside the asset block; bounds checked against `asset_bytes`
*/
bool FsReadActiveGameAssets(size_t asset_offset, size_t byte_count, void *dst);

/*
read `byte_count` raw bytes from the active game's save block (at `save_offset`) into `dst`
game defines its own layout inside the save block; bounds checked against `save_sectors * 512`
*/
bool FsReadActiveGameSave(size_t save_offset, size_t byte_count, void *dst);

/*
write `byte_count` raw bytes from `src` into the active game's save block (at `save_offset`)
bounds checked against `save_sectors * 512`
so a game can never write outside its own save block
*/
bool FsWriteActiveGameSave(size_t save_offset, size_t byte_count, const void *src);