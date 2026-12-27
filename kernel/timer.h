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



// PIT base oscillator frequency (1.193182 MHz)
#define PIT_BASE_HZ 1193182U
#define TIMER_TARGET_HZ 1000U // 1000 Hz = 1 millisecond per tick

/*
remap the 8259 PIC, load the 64 bit IDT, program PIT Channel 0 to 1000 Hz,
and enable hardware interrupts (`sti`)
*/
void TimerInit(void);

/*
returns total elapsed milliseconds since `TimerInit()` was called
*/
uint64_t TimerGetTicks(void);

/*
returns total elapsed seconds since `TimerInit()` was called
*/
uint64_t TimerGetSeconds(void);

/*
block for `ms` milliseconds using low power CPU halt (`hlt`) between timer ticks
*/
void TimerSleepMs(uint64_t ms);
