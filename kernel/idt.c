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
#include "idt.h"
#include "port_io.h"
#include "memory.h"
#include "panic.h"



#define PIC1_CMD 0x20
#define PIC1_DATA 0x21
#define PIC2_CMD 0xA0
#define PIC2_DATA 0xA1
#define PIC_EOI 0x20

typedef struct __attribute__((packed)) {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t  ist;
    uint8_t  type_attr;
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t zero;
} IdtEntry64;

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint64_t base;
} IdtDescriptor64;

extern void IsrDefaultExceptionStub(void);

static IdtEntry64 idt[256];
static IdtDescriptor64 idt_desc;

static inline void IoWait(void) {
    outb(0x80, 0);
}

static void PicRemap(void) {
    outb(PIC1_CMD, 0x11); IoWait();
    outb(PIC2_CMD, 0x11); IoWait();

    outb(PIC1_DATA, 0x20); IoWait(); // master PIC -> vectors 32..39
    outb(PIC2_DATA, 0x28); IoWait(); // slave PIC  -> vectors 40..47

    outb(PIC1_DATA, 0x04); IoWait();
    outb(PIC2_DATA, 0x02); IoWait();

    outb(PIC1_DATA, 0x01); IoWait();
    outb(PIC2_DATA, 0x01); IoWait();

    // start with all hardware IRQs masked;
    // drivers unmask their own IRQ via PicUnmaskIrq()

    outb(PIC1_DATA, 0xFF);
    outb(PIC2_DATA, 0xFF);
}

void ExceptionDefaultHandler(void) {
    KernelPanic("UNHANDLED CPU EXCEPTION");
}

void IdtSetGate(uint8_t vector, void *handler, uint8_t type_attr) {
    uint64_t addr = (uint64_t)handler;
    idt[vector].offset_low = (uint16_t)(addr & 0xFFFF);
    idt[vector].selector = 0x08; // higher half kernel code segment
    idt[vector].ist = 0;
    idt[vector].type_attr = type_attr;
    idt[vector].offset_mid = (uint16_t)((addr >> 16) & 0xFFFF);
    idt[vector].offset_high = (uint32_t)((addr >> 32) & 0xFFFFFFFF);
    idt[vector].zero = 0;
}

void PicUnmaskIrq(uint8_t irq) {
    uint16_t port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
    uint8_t line = (irq < 8) ? irq : (uint8_t)(irq - 8);
    uint8_t mask = inb(port);
    outb(port, (uint8_t)(mask & ~(1u << line)));
}

void PicMaskIrq(uint8_t irq) {
    uint16_t port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
    uint8_t line  = (irq < 8) ? irq : (uint8_t)(irq - 8);
    uint8_t mask  = inb(port);
    outb(port, (uint8_t)(mask | (1u << line)));
}

void PicSendEoi(uint8_t irq) {
    if (irq >= 8) {
        outb(PIC2_CMD, PIC_EOI);
    }

    outb(PIC1_CMD, PIC_EOI);
}

void IdtInit(void) {
    MemSet(idt, 0, sizeof(idt));

    PicRemap();

    // install default panic handler across all 32 CPU exception vectors
    for (uint8_t vec = 0; vec < 32; vec++) {
        IdtSetGate(vec, (void *)IsrDefaultExceptionStub, IDT_GATE_INTERRUPT);
    }

    idt_desc.limit = sizeof(idt) - 1;
    idt_desc.base  = (uint64_t)&idt[0];
    __asm__ volatile ("lidt %0" : : "m"(idt_desc));
}