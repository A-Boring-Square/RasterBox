#pragma once

#include <stdint.h>
#include <stddef.h>



void *memset(void *dst, int c, size_t n);

void *memcpy(void *__restrict dst, const void *__restrict src, size_t n);

void *memmove(void *dst, const void *src, size_t n);

int memcmp(const void *s1, const void *s2, size_t n);
