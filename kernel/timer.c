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
#include "idt.h"
#include "port_io.h"



#define PIT_CH0_DATA 0x40
#define PIT_CMD 0x43

extern void Irq0TimerStub(void);

static volatile uint64_t tick_count = 0;

void TimerTickHandler(void) {
    tick_count++;
    PicSendEoi(0);
}

void TimerInit(void) {
    IdtSetGate(
        IRQ0_TIMER_VECTOR,
        (void *)Irq0TimerStub,
        IDT_GATE_INTERRUPT
    );
    PicUnmaskIrq(0);

    uint16_t divisor = (uint16_t)(PIT_BASE_HZ / TIMER_TARGET_HZ);
    outb(PIT_CMD, 0x36);
    outb(PIT_CH0_DATA, (uint8_t)(divisor & 0xFF));
    outb(PIT_CH0_DATA, (uint8_t)((divisor >> 8) & 0xFF));

    tick_count = 0;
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