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

void *memset(void *dst, int c, size_t n) {
    uint8_t *d = (uint8_t*)dst;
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

        d = (uint8_t*)d64;
        n &= 7;
    }

    while (n--) {
        *d++ = val;
    }

    return dst;
}

void *memcpy(void *restrict dst, const void *restrict src, size_t n) {
    uint8_t *d = (uint8_t*)dst;
    const uint8_t *s = (const uint8_t *)src;

    while (n > 0 && (((uintptr_t)d | (uintptr_t)s) & 7) != 0) {
        *d++ = *s++;
        n--;
    }

    if (n >= 8) {
        uint64_t *d64 = (uint64_t*)d;
        const uint64_t *s64 = (const uint64_t *)s;
        size_t qwords = n >> 3;

        while (qwords--) {
            *d64++ = *s64++;
        }

        d = (uint8_t*)d64;
        s = (const uint8_t*)s64;
        n &= 7;
    }

    while (n--) {
        *d++ = *s++;
    }

    return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t*)dst;
    const uint8_t *s = (const uint8_t *)src;

    if (d == s || n == 0) return dst;

    if (d < s) {
        return memcpy(dst, src, n);
    }

    d += n;
    s += n;

    while (n--) {
        *--d = *--s;
    }

    return dst;
}

int memcmp(const void *s1, const void *s2, size_t n) {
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