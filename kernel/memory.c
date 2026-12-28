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

#include "memory.h"
#include <stdbool.h>


void *MemSet(void *dst, int c, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    uint8_t val = (uint8_t)c;

    while (n > 0 && ((uintptr_t)d & 7) != 0) {
        *d++ = val;
        n--;
    }

    if (n >= 8) {
        uint64_t wide = (uint64_t)val * 0x0101010101010101ULL;
        uint64_t *d64 = (uint64_t*)d;
        size_t qwords = n >> 3;

        while (qwords--) {
            *d64++ = wide;
        }

        d = (uint8_t *)d64;
        n &= 7;
    }

    while (n--) {
        *d++ = val;
    }

    return dst;
}

void *MemCopy(void *__restrict dst, const void *__restrict src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t*)src;

    while (n > 0 && (((uintptr_t)d | (uintptr_t)s) & 7) != 0) {
        *d++ = *s++;
        n--;
    }

    if (n >= 8) {
        uint64_t *d64 = (uint64_t *)d;
        const uint64_t *s64 = (const uint64_t*)s;
        size_t qwords = n >> 3;

        while (qwords--) {
            *d64++ = *s64++;
        }

        d = (uint8_t *)d64;
        s = (const uint8_t *)s64;
        n &= 7;
    }

    while (n--) {
        *d++ = *s++;
    }

    return dst;
}

void *MemMove(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t*)src;

    if (d == s || n == 0) {
        return dst;
    }

    if (d < s) {
        return MemCopy(dst, src, n);
    }

    d += n;
    s += n;
    while (n--) {
        *--d = *--s;
    }

    return dst;
}

int MemCompare(const void *s1, const void *s2, size_t n) {
    const uint8_t *a = (const uint8_t*)s1;
    const uint8_t *b = (const uint8_t*)s2;

    while (n--) {
        if (*a != *b) {
            return (int)*a - (int)*b;
        }
        a++;
        b++;
    }

    return 0;
}

// free block heap allocator (best fit + bidirectional O(1) coalescing)

#define BLOCK_MAGIC 0x424C4B48U // "BLKH"
#define HEAP_ALIGN 16

typedef struct __attribute__((aligned(16))) BlockHeader {
    uint32_t magic;
    uint32_t is_free;
    size_t size;
    struct BlockHeader *prev;
    struct BlockHeader *next;
} BlockHeader;

typedef struct {
    BlockHeader *head;
    uintptr_t start;
    size_t total_size;
} HeapDescriptor;

static HeapDescriptor KernelHeap;
static HeapDescriptor GameHeap;

static inline size_t AlignUp(size_t n, size_t align) {
    return (n + (align - 1)) & ~(align - 1);
}

static void HeapSetup(HeapDescriptor *heap, uintptr_t start, size_t total_size) {
    uintptr_t aligned_start = AlignUp(start, HEAP_ALIGN);
    size_t usable_total = total_size - (size_t)(aligned_start - start);

    heap->start = aligned_start;
    heap->total_size = usable_total;
    heap->head = (BlockHeader*)aligned_start;

    heap->head->magic = BLOCK_MAGIC;
    heap->head->is_free = 1;
    heap->head->size = usable_total - sizeof(BlockHeader);
    heap->head->prev = NULL;
    heap->head->next = NULL;
}

static BlockHeader *FindBestFit(BlockHeader *head, size_t req_size) {
    BlockHeader *best = NULL;
    BlockHeader *curr = head;

    while (curr) {
        if (curr->magic != BLOCK_MAGIC) {
            return NULL;
        }

        if (curr->is_free && curr->size >= req_size) {
            if (!best || curr->size < best->size) {
                best = curr;

                if (best->size == req_size) {
                    break;
                }
            }
        }

        curr = curr->next;
    }

    return best;
}

static void *HeapMalloc(HeapDescriptor *heap, size_t size) {
    if (!heap->head || size == 0) {
        return NULL;
    }

    size_t req_size  = AlignUp(size, HEAP_ALIGN);
    BlockHeader *blk = FindBestFit(heap->head, req_size);

    if (!blk) {
        return NULL;
    }

    if (blk->size >= req_size + sizeof(BlockHeader) + HEAP_ALIGN) {
        BlockHeader *split = (BlockHeader*)((uint8_t*)blk + sizeof(BlockHeader) + req_size);
        split->magic = BLOCK_MAGIC;
        split->is_free = 1;
        split->size = blk->size - req_size - sizeof(BlockHeader);
        split->prev = blk;
        split->next = blk->next;

        if (blk->next) {
            blk->next->prev = split;
        }

        blk->size = req_size;
        blk->next = split;
    }

    blk->is_free = 0;
    return (void*)((uint8_t*)blk + sizeof(BlockHeader));
}

static void HeapFree(HeapDescriptor *heap, void *ptr) {
    if (!ptr || !heap->head) {
        return;
    }

    uintptr_t addr = (uintptr_t)ptr;

    if (addr < heap->start + sizeof(BlockHeader) || addr >= heap->start + heap->total_size) {
        return;
    }

    BlockHeader *blk = (BlockHeader*)(addr - sizeof(BlockHeader));

    if (blk->magic != BLOCK_MAGIC || blk->is_free) {
        return;
    }

    blk->is_free = 1;

    if (blk->next && blk->next->magic == BLOCK_MAGIC && blk->next->is_free) {
        BlockHeader *next_blk = blk->next;
        blk->size += sizeof(BlockHeader) + next_blk->size;
        blk->next  = next_blk->next;

        if (next_blk->next) {
            next_blk->next->prev = blk;
        }

        next_blk->magic = 0;
    }

    if (blk->prev && blk->prev->magic == BLOCK_MAGIC && blk->prev->is_free) {
        BlockHeader *prev_blk = blk->prev;
        prev_blk->size += sizeof(BlockHeader) + blk->size;
        prev_blk->next  = blk->next;

        if (blk->next) {
            blk->next->prev = prev_blk;
        }

        blk->magic = 0;
    }
}

static void *HeapCalloc(HeapDescriptor *heap, size_t count, size_t size) {
    size_t total = count * size;

    if (count != 0 && total / count != size) {
        return NULL;
    }

    void *ptr = HeapMalloc(heap, total);

    if (ptr) {
        MemSet(ptr, 0, total);
    }
    return ptr;
}

static void *HeapRealloc(HeapDescriptor *heap, void *ptr, size_t new_size) {
    if (!ptr) {
        return HeapMalloc(heap, new_size);
    }

    if (new_size == 0) {
        HeapFree(heap, ptr);
        return NULL;
    }

    uintptr_t addr = (uintptr_t)ptr;

    if (addr < heap->start + sizeof(BlockHeader) || addr >= heap->start + heap->total_size) {
        return NULL;
    }

    BlockHeader *blk = (BlockHeader*)(addr - sizeof(BlockHeader));
    if (blk->magic != BLOCK_MAGIC) {
        return NULL;
    }

    size_t req_size = AlignUp(new_size, HEAP_ALIGN);

    if (blk->size >= req_size) {
        return ptr;
    }

    if (blk->next && blk->next->magic == BLOCK_MAGIC && blk->next->is_free &&
        (blk->size + sizeof(BlockHeader) + blk->next->size) >= req_size) {
        BlockHeader *next_blk = blk->next;
        blk->size += sizeof(BlockHeader) + next_blk->size;
        blk->next  = next_blk->next;

        if (next_blk->next) {
            next_blk->next->prev = blk;
        }

        next_blk->magic = 0;
        return ptr;
    }

    void *new_ptr = HeapMalloc(heap, new_size);

    if (!new_ptr) {
        return NULL;
    }

    MemCopy(new_ptr, ptr, blk->size);
    HeapFree(heap, ptr);
    return new_ptr;
}

static size_t HeapFreeBytes(const HeapDescriptor *heap) {
    size_t total = 0;
    for (const BlockHeader *curr = heap->head; curr; curr = curr->next) {
        if (curr->magic != BLOCK_MAGIC) {
            break;
        }

        if (curr->is_free) {
            total += curr->size;
        }
    }
    return total;
}

void HeapInit(void) {
    HeapSetup(
        &KernelHeap,
        (uintptr_t)KERNEL_HEAP_START,
        (size_t)KERNEL_HEAP_SIZE
    );
    GameHeapReset();
}

void GameHeapReset(void) {
    MemSet(
        (void*)GAME_HEAP_START,
        0,
        (size_t)GAME_HEAP_SIZE
    );
    HeapSetup(
        &GameHeap,
        (uintptr_t)GAME_HEAP_START,
        (size_t)GAME_HEAP_SIZE
    );
}

void *KMalloc(size_t size) {
    return HeapMalloc(&KernelHeap, size);
}

void *KCalloc(size_t count, size_t size) {
    return HeapCalloc(&KernelHeap, count, size);
}
void *KRealloc(void *ptr, size_t size) {
    return HeapRealloc(&KernelHeap, ptr, size);
}
void  KFree(void *ptr) {
    HeapFree(&KernelHeap, ptr);
}

void *GMalloc(size_t size) {
    return HeapMalloc(&GameHeap, size);
}

void *GCalloc(size_t count, size_t size) {
    return HeapCalloc(&GameHeap, count, size);
}

void *GRealloc(void *ptr, size_t size) {
    return HeapRealloc(&GameHeap, ptr, size);
}

void  GFree(void *ptr) {
    HeapFree(&GameHeap, ptr);
}

size_t KernelHeapFreeBytes(void) {
    return HeapFreeBytes(&KernelHeap);
}

size_t GameHeapFreeBytes(void) {
    return HeapFreeBytes(&GameHeap);
}

bool HeapSelfTest(int *failed_step) {
    int step = 0;

    HeapInit();

    size_t k_initial = KernelHeapFreeBytes();
    size_t g_initial = GameHeapFreeBytes();

    // verify initial capacities (~32 MB & ~16 MB)
    step = 1;
    if (k_initial < 0x01FF0000ULL || g_initial < 0x00FF0000ULL) {
        goto fail;
    }

    // allocate 3 adjacent blocks on Kernel Heap & verify non overlapping writes
    step = 2;
    uint8_t *a = (uint8_t*)KMalloc(1024);
    uint8_t *b = (uint8_t*)KMalloc(2048);
    uint8_t *c = (uint8_t*)KMalloc(1024);
    if (!a || !b || !c) {
        goto fail;
    }

    if (
        (uintptr_t)a < KERNEL_HEAP_START ||
        (uintptr_t)c >= KERNEL_HEAP_START + KERNEL_HEAP_SIZE
    ) {
        goto fail;
    }

    MemSet(a, 0xAA, 1024);
    MemSet(b, 0xBB, 2048);
    MemSet(c, 0xCC, 1024);

    if (a[0] != 0xAA || a[1023] != 0xAA || b[0] != 0xBB || c[1023] != 0xCC) {
        goto fail;
    }

    // test bidirectional coalescing (free middle B, then A, then C -> single 4KB+ block)
    step = 3;
    KFree(b);
    KFree(a);
    KFree(c);

    if (KernelHeapFreeBytes() != k_initial) {
        goto fail;
    }

    uint8_t *merged = (uint8_t*)KMalloc(4096);

    if (merged != a) {
        goto fail;
    }

    KFree(merged);

    // Test KCalloc zero initialization & KRealloc data preservation
    step = 4;
    uint32_t *arr = (uint32_t*)KCalloc(64, sizeof(uint32_t));

    if (!arr) {
        goto fail;
    }

    for (int i = 0; i < 64; i++) {
        if (arr[i] != 0) {
            goto fail;
        }

        arr[i] = (uint32_t)(0x1000 + i);
    }

    uint32_t *arr_big = (uint32_t*)KRealloc(arr, 256 * sizeof(uint32_t));

    if (!arr_big) {
        goto fail;
    }

    for (int i = 0; i < 64; i++) {
        if (arr_big[i] != (uint32_t)(0x1000 + i)){
            goto fail;
        }
    }

    KFree(arr_big);

    // test game heap isolation & cross memory rejection
    step = 5;
    uint8_t *g1 = (uint8_t*)GMalloc(4096);
    uint8_t *g2 = (uint8_t*)GMalloc(8192);
    if (!g1 || !g2) {
        goto fail;
    }

    if ((uintptr_t)g1 < GAME_HEAP_START || (uintptr_t)g2 >= GAME_HEAP_START + GAME_HEAP_SIZE) {
        goto fail;
    }

    size_t g_before = GameHeapFreeBytes();
    KFree(g1);

    if (GameHeapFreeBytes() != g_before) {
        goto fail;
    }

    // test GameHeapReset() wipe & reclaim
    step = 6;
    MemSet(g1, 0x55, 4096);
    GameHeapReset();

    if (GameHeapFreeBytes() != g_initial || g1[0] != 0) {
        goto fail;
    }

    if (KernelHeapFreeBytes() != k_initial) {
        goto fail;
    }

    if (failed_step) {
        *failed_step = 0;
    }

    return true;

fail:
    if (failed_step) {
        *failed_step = step;
    }

    return false;
}