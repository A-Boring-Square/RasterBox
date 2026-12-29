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



// segment selectors
#define GDT_NULL_SEL 0x00
#define GDT_KERNEL_CODE_SEL 0x08
#define GDT_KERNEL_DATA_SEL 0x10
#define GDT_USER_DATA_SEL 0x18 // placed before user code for x86_64 SYSRET compatibility
#define GDT_USER_CODE_SEL 0x20
#define GDT_TSS_SEL 0x28 // 16 byte system descriptor (occupies 0x28 and 0x30)

// ring 3 selectors with RPL = 3
#define GDT_USER_DATA_RPL3 (GDT_USER_DATA_SEL | 3)
#define GDT_USER_CODE_RPL3 (GDT_USER_CODE_SEL | 3)

/*
initialize and load the permanent higher half GDT and 64 bit TSS
must be called before loading the IDT or enabling interrupts (`sti`)
*/
void GdtInit(void);

/*
update the ring 0 kernel stack pointer (RSP0) stored in the TSS
called before entering ring 3 so interrupts/syscalls land on a clean kernel stack
*/
void GdtSetKernelStack(uint64_t rsp0);