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
#include "gdt.h"
#include "memory.h"

// 64 bit task state segment (104 bytes)
typedef struct __attribute__((packed)) {
    uint32_t reserved0;
    uint64_t rsp0; // kernel stack pointer loaded on ring 3 -> ring 0 transition
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist1;
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iopb_offset;
} Tss64;

// 16 byte system segment descriptor for 64 bit TSS
typedef struct __attribute__((packed)) {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_mid;
    uint8_t  access;
    uint8_t  granularity;
    uint8_t  base_high;
    uint32_t base_upper;
    uint32_t reserved;
} TssDescriptor64;

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint64_t base;
} GdtPointer;

// 5 standard 8 byte entries + 1 16-byte TSS descriptor = 7 qwords (56 bytes)
static uint64_t gdt_entries[7];
static Tss64 kernel_tss;
static GdtPointer gdtr;

extern void GdtFlushAsm(GdtPointer *gdtr, uint16_t tss_sel);

static void GdtWriteTssDescriptor(int index, uint64_t base, uint32_t limit) {
    TssDescriptor64 *desc = (TssDescriptor64*)&gdt_entries[index];
    desc->limit_low = (uint16_t)(limit & 0xFFFF);
    desc->base_low = (uint16_t)(base & 0xFFFF);
    desc->base_mid = (uint8_t)((base >> 16) & 0xFF);
    desc->access = 0x89; // present, DPL=0, type=0x9 (available 64 bit TSS)
    desc->granularity = (uint8_t)((limit >> 16) & 0x0F);
    desc->base_high = (uint8_t)((base >> 24) & 0xFF);
    desc->base_upper = (uint32_t)((base >> 32) & 0xFFFFFFFF);
    desc->reserved = 0;
}

void GdtSetKernelStack(uint64_t rsp0) {
    kernel_tss.rsp0 = rsp0;
}

void GdtInit(void) {
    MemSet(gdt_entries, 0, sizeof(gdt_entries));
    MemSet(&kernel_tss, 0, sizeof(kernel_tss));

    // set default kernel stack top (50 MB kernel memory) and disable user I/O bitmap
    kernel_tss.rsp0 = 0xFFFFFFFF831FFFF0ULL;
    kernel_tss.iopb_offset = sizeof(Tss64);

    // 0x00: null descriptor
    gdt_entries[0] = 0x0000000000000000ULL;

    // 0x08: kernel code (64 bit, DPL=0, exec/read)
    gdt_entries[1] = 0x00AF9A000000FFFFULL;

    // 0x10: kernel data (DPL=0, read/write)
    gdt_entries[2] = 0x00CF92000000FFFFULL;

    // 0x18: user data (DPL=3, read/write)
    gdt_entries[3] = 0x00CFF2000000FFFFULL;

    // 0x20: user code (64 bit, DPL=3, exec/read)
    gdt_entries[4] = 0x00AFFA000000FFFFULL;

    // 0x28..0x30: 64 bit TSS Descriptor
    GdtWriteTssDescriptor(5, (uint64_t)&kernel_tss, sizeof(Tss64) - 1);

    gdtr.limit = sizeof(gdt_entries) - 1;
    gdtr.base  = (uint64_t)&gdt_entries[0];

    GdtFlushAsm(&gdtr, GDT_TSS_SEL);
}