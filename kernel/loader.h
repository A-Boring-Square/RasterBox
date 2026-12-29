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
#include <stdbool.h>

typedef enum {
    LOADER_RESULT_OK = 0, // game ran and exited cleanly via SYS_EXIT
    LOADER_RESULT_LOAD_FAILED = 1, // failed to read cartridge from RasterFS
    LOADER_RESULT_FAULTED = 2, // game triggered a CPU exception (#PF, #GP, #DE, etc.)
} LoaderResult;

/*
install ring 3 fault recovery hooks in the IDT so game crashes unwind cleanly
back to the shell instead of triggering a system-wide KernelPanic
*/
void LoaderInit(void);

/*
execute the cartridge binary already loaded at BOOT_INFO->game_base (0x00400000) in ring 3
and block until it exits or faults; restores VGA, input, and game heap before returning
*/
LoaderResult LoaderRunGame(int *out_exit_code);

/*
returns true if a ring 3 game is currently executing
*/
bool LoaderIsGameRunning(void);

/*
terminate the currently active game immediately and unwind back to LoaderRunGame()
(called by RB_SYS_EXIT or the ring 3 CPU fault handler)
*/
void LoaderAbortActiveGame(LoaderResult reason, int exit_code);
