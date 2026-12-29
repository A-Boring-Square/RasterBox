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

/*
IMPORTANT!!!
THESE SYSTEM CALL DEFINES MUST MATCH THOSE FOUND IN
`sdk/include/syscall_tables.h`
*/

/*
exit the game and return control to the RasterBox shell
set RDI to the exit value
normal exit is 0; all other numbers indicate an error
*/
#define RB_SYS_EXIT 0

/*
clear the VGA backbuffer
set RDI to the palette color slot (0..255) to fill the screen with
*/
#define RB_SYS_VGA_CLEAR 1

/*
swap the VGA backbuffer to the visible display (vsynced)
takes no arguments
*/
#define RB_SYS_VGA_FLIP 2

/*
draw a single pixel to the VGA backbuffer
set RDI to the X coordinate (0..319)
set RSI to the Y coordinate (0..239)
set RDX to the palette color slot (0..255)
*/
#define RB_SYS_VGA_PUT_PIXEL 3

/*
draw a filled rectangle to the VGA backbuffer
set RDI to the starting X coordinate
set RSI to the starting Y coordinate
set RDX to the rectangle width in pixels
set R10 to the rectangle height in pixels
set R8 to the palette color slot (0..255)
*/
#define RB_SYS_VGA_DRAW_RECT 4

/*
draw text to the VGA backbuffer using the currently active font
set RDI to the starting X coordinate
set RSI to the starting Y coordinate
set RDX to a pointer to the NULL terminated string
set R10 to the foreground palette color slot
set R8 to the background palette color slot
*/
#define RB_SYS_VGA_DRAW_TEXT 5

/*
draw centered, automatically word wrapped text to the VGA backbuffer (supports `\n`)
set RDI to the center X coordinate
set RSI to the center Y coordinate
set RDX to a pointer to the NULL terminated string
set R10 to the foreground palette color slot
set R8 to the background palette color slot
*/
#define RB_SYS_VGA_DRAW_TEXT_C 6

/*
set a single 6 bit VGA DAC palette entry (0..63 per channel)
set RDI to the palette slot index (0..255)
set RSI to the red intensity (0..63)
set RDX to the green intensity (0..63)
set R10 to the blue intensity (0..63)
*/
#define RB_SYS_VGA_SET_COLOR 7

/*
bulk load a flat byte list of RGB palette entries (0..63 per channel) into the VGA DAC
set RDI to a pointer to a flat uint8_t array of [R0, G0, B0, R1, G1, B1, ...] (3 * count bytes)
set RSI to the starting palette slot index (0..255)
set RDX to the number of colors to load
*/
#define RB_SYS_VGA_LOAD_PALETTE 8

/*
restore the default 16 color RasterBox system palette
takes no arguments
*/
#define RB_SYS_VGA_RESET_PALETTE 9

/*
set a custom 1 bit packed bitmap font for text rendering
set RDI to the glyph width in pixels
set RSI to the glyph height in pixels
set RDX to the ASCII code of the first character in the font (e.g. 32)
set R10 to the number of characters in the font (1..256)
set R8 to a pointer to the flat uint8_t[] glyph bitmap array
*/
#define RB_SYS_VGA_SET_FONT 10

/*
restore the built in 8x8 RasterBox font
takes no arguments
*/
#define RB_SYS_VGA_RESET_FONT 11

/*
get total elapsed milliseconds since system boot
takes no arguments
returns elapsed milliseconds in RAX
*/
#define RB_SYS_TIMER_TICKS 12

/*
sleep for a duration using low power CPU halt between timer ticks
set RDI to the number of milliseconds to sleep
*/
#define RB_SYS_TIMER_SLEEP_MS 13

/*
check if a key is currently held down
set RDI to the `KeyCode` enum value (found in `keyboard.h`)
returns 1 in RAX if held down, 0 otherwise
*/
#define RB_SYS_KEY_IS_DOWN 14

/*
check if a key transitioned from up to down since the last check (consumes the press edge)
set RDI to the KeyCode enum value (found in `keyboard.h`)
returns 1 in RAX if pressed, 0 otherwise
*/
#define RB_SYS_KEY_WAS_PRESSED 15

/*
pop the next typed ASCII character from the keyboard ring buffer
takes no arguments
returns the ASCII character in RAX, or 0 ('\0') if the buffer is empty
*/
#define RB_SYS_KEY_GET_CHAR 16

/*
write the current mouse state into a flat int32_t[8] list in user memory:
    [0] = x (0..319),
    [1] = y (0..239),
    [2] = dx,
    [3] = dy,
    [4] = scroll,
    [5] = left (0/1),
    [6] = right (0/1),
    [7] = middle (0/1)

set RDI to a pointer to an int32_t[8] buffer (32 bytes)
*/
#define RB_SYS_MOUSE_GET_STATE 17

/*
read and reset accumulated relative mouse movement deltas (dx, dy)
set RDI to a pointer to an `int32_t` for dx (or 0/NULL to ignore)
set RSI to a pointer to an `int32_t` for dy (or 0/NULL to ignore)
*/
#define RB_SYS_MOUSE_CONSUME_DLT 18

/*
read and reset accumulated mouse scroll wheel ticks (+ = down, - = up)
takes no arguments
returns signed scroll delta in RAX
*/
#define RB_SYS_MOUSE_CONSUME_SCR 19

/*
check if a mouse button transitioned from up to down since the last check (consumes the edge)
set RDI to the `MouseButton` enum value (0 = left, 1 = right, 2 = middle)
returns 1 in RAX if pressed, 0 otherwise
*/
#define RB_SYS_MOUSE_WAS_PRESSED 20

/*
allocate `size` bytes on the heap
set RDI to the requested byte size
returns a pointer in RAX (within 0x01A00000..0x029FFFFF), or 0 (NULL) on failure
*/
#define RB_SYS_MALLOC 21

/*
free a previously allocated pointer on the heap
set RDI to the pointer returned by RB_SYS_MALLOC or RB_SYS_REALLOC
*/
#define RB_SYS_FREE 22

/*
resize an existing allocation on the heap to `new_size` bytes
set RDI to the existing heap pointer (or 0/NULL to behave like malloc)
set RSI to the new byte size
returns the resized pointer in RAX, or 0 (NULL) on failure
*/
#define RB_SYS_REALLOC 23

/*
get the exact byte size of the active cartridge's raw asset block
takes no arguments
returns asset block size in bytes in RAX (0 if no assets are attached)
*/
#define RB_SYS_FS_ASSET_SIZE 24

/*
read raw bytes from the active cartridge's asset block into user memory
set RDI to the byte offset within the asset block
set RSI to the number of bytes to read
set RDX to a pointer to the destination buffer
returns 1 in RAX on success, 0 on failure or out of bounds read
*/
#define RB_SYS_FS_READ_ASSETS 25

/*
get the total byte capacity of the active cartridge's reserved save block (save_sectors * 512)
takes no arguments
returns save block capacity in bytes in RAX
*/
#define RB_SYS_FS_SAVE_SIZE 26

/*
read raw bytes from the active cartridge's persistent save block into user memory
set RDI to the byte offset within the save block
set RSI to the number of bytes to read
set RDX to a pointer to the destination buffer in user memory
returns 1 in RAX on success, 0 on failure or out-of-bounds read
*/
#define RB_SYS_FS_READ_SAVE 27

/*
write raw bytes from memory to the active cartridge's persistent save block on disk
set RDI to the byte offset within the save block
set RSI to the number of bytes to write
set RDX to a pointer to the source buffer
returns 1 in RAX on success, 0 on failure or out of bounds write
*/
#define RB_SYS_FS_WRITE_SAVE 28

/*
register all standard RasterBox syscalls via `RegisterSyscall()`
(must be called after `SyscallInit()`)
*/
void UserLibInit(void);
