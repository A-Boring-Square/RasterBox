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
#include "timer.h"
#include "port_io.h"
#include "memory.h"

// PIT ports
#define PIT_CH0_DATA 0x40
#define PIT_CMD 0x43

// 8259 PIC ports
#define PIC1_CMD 0x20
#define PIC1_DATA 0x21
#define PIC2_CMD 0xA0
#define PIC2_DATA 0xA1
#define PIC_EOI 0x20

// 64 bit IDT gate descriptor (16 bytes)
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

extern void Irq0TimerStub(void);

static IdtEntry64 idt[256];
static IdtDescriptor64 idt_desc;
static volatile uint64_t tick_count = 0;

static inline void IoWait(void) {
    outb(0x80, 0);
}

static void IdtSetGate(uint8_t vector, void *handler, uint8_t type_attr) {
    uint64_t addr = (uint64_t)handler;
    idt[vector].offset_low = (uint16_t)(addr & 0xFFFF);
    idt[vector].selector = 0x08; // Kernel 64-bit code segment
    idt[vector].ist = 0;
    idt[vector].type_attr = type_attr;
    idt[vector].offset_mid = (uint16_t)((addr >> 16) & 0xFFFF);
    idt[vector].offset_high = (uint32_t)((addr >> 32) & 0xFFFFFFFF);
    idt[vector].zero = 0;
}

static void PicRemap(void) {
    // save existing masks
    uint8_t mask1 = inb(PIC1_DATA);
    uint8_t mask2 = inb(PIC2_DATA);

    // ICW1: start initialization sequence in cascade mode
    outb(PIC1_CMD, 0x11); IoWait();
    outb(PIC2_CMD, 0x11); IoWait();

    // ICW2: remap master PIC to vector 32 (0x20) and slave PIC to vector 40 (0x28)
    outb(PIC1_DATA, 0x20); IoWait();
    outb(PIC2_DATA, 0x28); IoWait();

    // ICW3: tell Master PIC there is a slave PIC at IRQ2 (0000 0100)
    outb(PIC1_DATA, 0x04); IoWait();
    outb(PIC2_DATA, 0x02); IoWait();

    // ICW4: 8086/88 mode
    outb(PIC1_DATA, 0x01); IoWait();
    outb(PIC2_DATA, 0x01); IoWait();

    // mask all IRQs except IRQ0 (bit 0 = 0 -> enabled)
    (void)mask1;
    (void)mask2;
    outb(PIC1_DATA, 0xFE);
    outb(PIC2_DATA, 0xFF);
}

void TimerTickHandler(void) {
    tick_count++;
    outb(PIC1_CMD, PIC_EOI);
}

void TimerInit(void) {
    MemSet(idt, 0, sizeof(idt));

    // remap hardware IRQs to vectors 32..47 so they don't collide with CPU exceptions 0..31
    PicRemap();

    // install IRQ0 (vector 32) 64 bit interrupt gate (present, DPL=0, interrupt gate = 0x8E)
    IdtSetGate(32, (void *)Irq0TimerStub, 0x8E);

    idt_desc.limit = sizeof(idt) - 1;
    idt_desc.base  = (uint64_t)&idt[0];
    __asm__ volatile ("lidt %0" : : "m"(idt_desc));

    // program PIT Channel 0: access lobyte/hibyte, mode 3 (square wave), binary
    uint16_t divisor = (uint16_t)(PIT_BASE_HZ / TIMER_TARGET_HZ);
    outb(PIT_CMD, 0x36);
    outb(PIT_CH0_DATA, (uint8_t)(divisor & 0xFF));
    outb(PIT_CH0_DATA, (uint8_t)((divisor >> 8) & 0xFF));

    tick_count = 0;

    // enable hardware interrupts
    __asm__ volatile ("sti");
}

uint64_t TimerGetTicks(void) {
    return tick_count;
}

uint64_t TimerGetSeconds(void) {
    return tick_count / TIMER_TARGET_HZ;
}

void TimerSleepMs(uint64_t ms) {
    uint64_t target = tick_count + ms;
    while (tick_count < target) {
        __asm__ volatile ("hlt");
    }
}