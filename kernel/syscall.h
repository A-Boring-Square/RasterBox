/*
Copyright (c) 2026 A-Boring-Square
Licensed under the MIT License.
*/
#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define MAX_SYSCALLS 256

typedef uint64_t (*SyscallHandler)(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5
);

/*
enable EFER.SCE and configure STAR, LSTAR, and SFMASK MSRs
for native x86_64 `syscall`/`sysret`
*/
void SyscallInit(void);

/*
update the Ring 0 kernel stack pointer used when a Ring 3 game executes `syscall`
*/
void SyscallSetKernelStack(uint64_t rsp0);

/*
register a kernel function for syscall `number` (0 .. MAX_SYSCALLS - 1)
*/
bool RegisterSyscall(uint32_t number, SyscallHandler handler);

/*
unregister syscall `number`
*/
void UnregisterSyscall(uint32_t number);

/*
returns true only if `[ptr, ptr + len)`
lies completely inside the 20 MB game slot or 16 MB game heap
*/
bool SyscallIsValidUserPtr(const void *ptr, size_t len);

/*
returns true only if `str` is a valid null-terminated string within
`max_len` bytes in game memory
*/
bool SyscallIsValidUserString(const char *str, size_t max_len);
