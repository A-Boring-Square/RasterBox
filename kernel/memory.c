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

        d = (uint8_t *)d64;
        s = (const uint8_t *)s64;
        n &= 7;
    }

    while (n--) {
        *d++ = *s++;
    }

    return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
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