#pragma once

#include <stdint.h>
#include <stddef.h>

/*
the starting virtual address for the VGA display's MMIO slots
*/
#define VGA_DRIVER_VGA_MEMORY_START 0xFFFFFFFF832A0000ULL

/*
the ending virtual address for the VGA display's MMIO slots
*/
#define VGA_DRIVER_VGA_MEMORY_END 0xFFFFFFFF832AFFFFULL

/*
defines the VGA display's width in pixels
*/
#define VGA_WIDTH 320

/*
defines the VGA display's height in pixels
*/
#define VGA_HEIGHT 240

/*
defines a maximum of 256 unique RGB888 colors
for use in a palette
*/
#define VGA_PALETTE_SIZE 256

/*
defines the horizontal center of the VGA display in pixels
*/
#define VGA_DISPLAY_CENTER_WIDTH 160

/*
defines the vertical center of the VGA display in pixels
*/
#define VGA_DISPLAY_CENTER_HEIGHT 120

// Default System Palette Indices
#define VGA_DRIVER_SYSTEM_COLOR_BLACK 0
#define VGA_DRIVER_SYSTEM_COLOR_WHITE 1
#define VGA_DRIVER_SYSTEM_COLOR_RED 2
#define VGA_DRIVER_SYSTEM_COLOR_CYAN 3
#define VGA_DRIVER_SYSTEM_COLOR_GOLD 4
#define VGA_DRIVER_SYSTEM_COLOR_GREEN 5
#define VGA_DRIVER_SYSTEM_COLOR_PURPLE 6
#define VGA_DRIVER_SYSTEM_COLOR_SLATE 7
#define VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT 0xFF

/*
VGA color palette entry
stored in RGB888 format
for use with `VGALoadPalette`
*/
typedef struct __attribute__((packed)) {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} VgaColor;

/*
initialize the VGA driver
*/
void VGAInit(void);

/*
clear the VGA display with a VGA palette color
or a VGA driver system color depending
on what palette is loaded
*/
void VGAClear(uint8_t color);

/*
flip the double buffer to display on the VGA display
*/
void VGAFlip(void);

/*
sets a VGA color slot to the RGB value
*/
void VGASetColor(uint8_t index, uint8_t r, uint8_t g, uint8_t b);

/*
load a list of colors at once to make a palette by writing to multiple slots
*/
void VGALoadPalette(const VgaColor *colors, uint8_t start_index, size_t count);

/*
reset the palette to the VGA driver system palette
*/
void VGAResetSystemPallete(void);

/*
draw a pixel with the color defined for the color palette slot
at the x and y coordinates you define within range of the display height and width
*/
void VGAPutPixel(int x, int y, uint8_t color);

/*
draw a filled rectangle of width `w` and height `h` starting at top-left (`x`, `y`)
using the specified palette color index
*/
void VGADrawRect(int x, int y, int w, int h, uint8_t color);

/*
draw a single 8x8 ASCII character at (`x`, `y`) with foreground color `fg`
and background color `bg` (pass `VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT` for no background)
*/
void VGADrawChar(int x, int y, char c, uint8_t fg, uint8_t bg);

/*
draw a null terminated ASCII string starting at (`x`, `y`) with newline support,
using foreground color `fg` and background color `bg`
*/
void VGADrawText(int x, int y, const char *str, uint8_t fg, uint8_t bg);

/*
draw a null terminated ASCII string centered around the (`cx`, `cy`) coordinates
using foreground color `fg` and background color `bg`
*/
void VGADrawTextCentered(int cx, int cy, const char *str, uint8_t fg, uint8_t bg);
