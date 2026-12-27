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


#define KERNEL_HEAP_START 0xFFFFFFFF83800000ULL
#define KERNEL_HEAP_SIZE 0x02000000ULL

#define GAME_HEAP_START 0x0000000001A00000ULL
#define GAME_HEAP_SIZE 0x01000000ULL

void *MemSet(void *dst, int c, size_t n);

void *MemCopy(void *__restrict dst, const void *__restrict src, size_t n);

void *MemMove(void *dst, const void *src, size_t n);

int MemCompare(const void *s1, const void *s2, size_t n);

/*
sets up the heap for both
the game heap and kernel heap
*/
void HeapInit(void);

/*
zeros the game heap
*/
void GameHeapReset(void);

/*
allocate memory on the kernel heap
only works in ring 0
returns `NULL` on failure
*/
void *KMalloc(size_t size);

/*
*/
void *KCalloc(size_t count, size_t size);

/*
*/
void *KRealloc(void *ptr, size_t new_size);

/*
free memory on the kernel heap
only works in ring 0
*/
void KFree(void *ptr);

/*
allocate memory on the game heap
both the kernel and game can call this
returns `NULL` on failure
*/
void *GMalloc(size_t size);

/*
*/
void *GCalloc(size_t count, size_t size);

/*
*/
void *GRealloc(void *ptr, size_t new_size);

/*
free memory on the game heap
both the kernel and game can call this
*/
void  GFree(void *ptr);

/*
returns how much free space is
available on the kernel heap
*/
size_t KernelHeapFreeBytes(void);

/*
returns how much free space is
available on the game heap
*/
size_t GameHeapFreeBytes(void);

/*
run a boot time self test of the kernel and game heaps before other subsystems initialize;
returns true if all checks pass, or sets *failed_step (1..6) and returns false on failure
*/
bool HeapSelfTest(int *failed_step);