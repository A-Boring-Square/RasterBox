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
SOFTWAR
E.
*/
#pragma once

#include <stdint.h>



// IDT gate types
#define IDT_GATE_INTERRUPT 0x8E // 64-bit ring 0 interrupt gate (clears IF)
#define IDT_GATE_TRAP 0x8F // 64 bit ring 0 trap gate
#define IDT_GATE_USER_INT 0xEE // 64 bit ring 3 callable interrupt gate (DPL=3)

// remapped 8259 PIC Vectors
#define IRQ0_TIMER_VECTOR 32
#define IRQ1_KBD_VECTOR 33

/*
remap the 8259 PIC, install default CPU exception handlers (vectors 0..31),
and load the 64 bit IDT (must be called after GdtInit())
*/
void IdtInit(void);

/*
register a 64 bit interrupt or trap gate in the IDT at `vector`
*/
void IdtSetGate(uint8_t vector, void *handler, uint8_t type_attr);

/*
enable (unmask) a specific hardware IRQ line (0..15) on the 8259 PIC
*/
void PicUnmaskIrq(uint8_t irq);

/*
disable (mask) a specific hardware IRQ line (0..15) on the 8259 PIC
*/
void PicMaskIrq(uint8_t irq);

/*
send end O=of interrupt (EOI) signal to the 8259 PIC for `irq` (0..15)
*/
void PicSendEoi(uint8_t irq);