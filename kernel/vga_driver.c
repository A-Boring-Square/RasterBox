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

#include <stdint.h>
#include <stddef.h>

#include "vga_driver.h"
#include "memory.h"
#include "port_io.h"



static volatile uint8_t *const vga_vram = (volatile uint8_t*)VGA_DRIVER_VGA_MEMORY_START;
static uint8_t backbuffer[VGA_WIDTH * VGA_HEIGHT];

// compact 8x8 arcade bitmap font (ASCII 32..95)
static const uint8_t FONT[64][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // ' ' (32)
    {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00}, // '!' (33)
    {0x66,0x66,0x24,0x00,0x00,0x00,0x00,0x00}, // '"' (34)
    {0x6C,0x6C,0xFE,0x6C,0xFE,0x6C,0x6C,0x00}, // '#' (35)
    {0x18,0x3E,0x60,0x3C,0x06,0x7C,0x18,0x00}, // '$' (36)
    {0x00,0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00}, // '%' (37)
    {0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00}, // '&' (38)
    {0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00}, // ''' (39)
    {0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00}, // '(' (40)
    {0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00}, // ')' (41)
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00}, // '*' (42)
    {0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00}, // '+' (43)
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, // ',' (44)
    {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00}, // '-' (45)
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, // '.' (46)
    {0x06,0x0C,0x18,0x30,0x60,0xC0,0x80,0x00}, // '/' (47)
    {0x7C,0xC6,0xCE,0xDE,0xF6,0xE6,0x7C,0x00}, // '0' (48)
    {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00}, // '1' (49)
    {0x7C,0xC6,0x06,0x1C,0x30,0x66,0xFE,0x00}, // '2' (50)
    {0x7C,0xC6,0x06,0x3C,0x06,0xC6,0x7C,0x00}, // '3' (51)
    {0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x1E,0x00}, // '4' (52)
    {0xFE,0xC0,0xFC,0x06,0x06,0xC6,0x7C,0x00}, // '5' (53)
    {0x38,0x60,0xC0,0xFC,0xC6,0xC6,0x7C,0x00}, // '6' (54)
    {0xFE,0xC6,0x0C,0x18,0x30,0x30,0x30,0x00}, // '7' (55)
    {0x7C,0xC6,0xC6,0x7C,0xC6,0xC6,0x7C,0x00}, // '8' (56)
    {0x7C,0xC6,0xC6,0x7E,0x06,0x0C,0x78,0x00}, // '9' (57)
    {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00}, // ':' (58)
    {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x30}, // ';' (59)
    {0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00}, // '<' (60)
    {0x00,0x00,0x7E,0x00,0x00,0x7E,0x00,0x00}, // '=' (61)
    {0x30,0x18,0x0C,0x06,0x0C,0x18,0x30,0x00}, // '>' (62)
    {0x7C,0xC6,0x0C,0x18,0x18,0x00,0x18,0x00}, // '?' (63)
    {0x7C,0xC6,0xDE,0xDE,0xDE,0xC0,0x78,0x00}, // '@' (64)
    {0x38,0x6C,0xC6,0xC6,0xFE,0xC6,0xC6,0x00}, // 'A' (65)
    {0xFC,0x66,0x66,0x7C,0x66,0x66,0xFC,0x00}, // 'B' (66)
    {0x3C,0x66,0xC0,0xC0,0xC0,0x66,0x3C,0x00}, // 'C' (67)
    {0xF8,0x6C,0x66,0x66,0x66,0x6C,0xF8,0x00}, // 'D' (68)
    {0xFE,0x62,0x68,0x78,0x68,0x62,0xFE,0x00}, // 'E' (69)
    {0xFE,0x62,0x68,0x78,0x68,0x60,0xF0,0x00}, // 'F' (70)
    {0x3C,0x66,0xC0,0xC0,0xCE,0x66,0x3E,0x00}, // 'G' (71)
    {0xC6,0xC6,0xC6,0xFE,0xC6,0xC6,0xC6,0x00}, // 'H' (72)
    {0x7E,0x18,0x18,0x18,0x18,0x18,0x7E,0x00}, // 'I' (73)
    {0x1E,0x0C,0x0C,0x0C,0xCC,0xCC,0x78,0x00}, // 'J' (74)
    {0xE6,0x66,0x6C,0x78,0x6C,0x66,0xE6,0x00}, // 'K' (75)
    {0xF0,0x60,0x60,0x60,0x62,0x66,0xFE,0x00}, // 'L' (76)
    {0xC6,0xEE,0xFE,0xFE,0xD6,0xC6,0xC6,0x00}, // 'M' (77)
    {0xC6,0xE6,0xF6,0xDE,0xCE,0xC6,0xC6,0x00}, // 'N' (78)
    {0x7C,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00}, // 'O' (79)
    {0xFC,0x66,0x66,0x7C,0x60,0x60,0xF0,0x00}, // 'P' (80)
    {0x7C,0xC6,0xC6,0xC6,0xD6,0xDE,0x7C,0x06}, // 'Q' (81)
    {0xFC,0x66,0x66,0x7C,0x6C,0x66,0xE6,0x00}, // 'R' (82)
    {0x7C,0xC6,0x60,0x38,0x0C,0xC6,0x7C,0x00}, // 'S' (83)
    {0x7E,0x7E,0x5A,0x18,0x18,0x18,0x3C,0x00}, // 'T' (84)
    {0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00}, // 'U' (85)
    {0xC6,0xC6,0xC6,0xC6,0xC6,0x6C,0x38,0x00}, // 'V' (86)
    {0xC6,0xC6,0xC6,0xD6,0xFE,0xEE,0xC6,0x00}, // 'W' (87)
    {0xC6,0x6C,0x38,0x38,0x38,0x6C,0xC6,0x00}, // 'X' (88)
    {0x66,0x66,0x66,0x3C,0x18,0x18,0x3C,0x00}, // 'Y' (89)
    {0xFE,0xC6,0x8C,0x18,0x32,0x66,0xFE,0x00}, // 'Z' (90)
    {0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00}, // '[' (91)
    {0xC0,0x60,0x30,0x18,0x0C,0x06,0x02,0x00}, // '\' (92)
    {0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00}, // ']' (93)
    {0x10,0x38,0x6C,0xC6,0x00,0x00,0x00,0x00}, // '^' (94)
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF}, // '_' (95)
};

// built-in 8x8 system font descriptor
static const VgaFont SystemBaseFont = {
    .glyphs = &FONT[0][0],
    .first_char = 32,
    .char_count = 64,
    .width = 8,
    .height = 8,
    .uppercase_only = 1
};

static const VgaFont *active_font = &SystemBaseFont;

// system default pallet
static const VgaColor SystemBasePallete[8] = {
    {10, 10, 18}, // VGA_DRIVER_SYSTEM_COLOR_BLACK
    {255, 255, 255}, // VGA_DRIVER_SYSTEM_COLOR_WHITE
    {255, 42, 109}, // VGA_DRIVER_SYSTEM_COLOR_RED
    {5, 217, 232}, // VGA_DRIVER_SYSTEM_COLOR_CYAN
    {255, 211, 0}, // VGA_DRIVER_SYSTEM_COLOR_GOLD
    {57, 255, 20}, // VGA_DRIVER_SYSTEM_COLOR_GREEN
    {157, 78, 221}, // VGA_DRIVER_SYSTEM_COLOR_PURPLE
    {36, 36, 58}, // VGA_DRIVER_SYSTEM_COLOR_SLATE
};

static void VGAEnterModeX320x240(void) {
    outw(0x3C4, 0x0604);
    outw(0x3C4, 0x0100);
    outb(0x3C2, 0xE3);
    outw(0x3C4, 0x0300);

    outb(0x3D4, 0x11);
    uint8_t crtc11 = inb(0x3D5);
    outb(0x3D5, crtc11 & 0x7F);

    static const uint16_t crtc_240[] = {
        0x0D06, 0x3E07, 0x4109, 0xEA10, 0xAC11,
        0xDF12, 0x0014, 0xE715, 0x0616, 0xE317
    };

    for (size_t i = 0; i < sizeof(crtc_240) / sizeof(crtc_240[0]); i++) {
        outw(0x3D4, crtc_240[i]);
    }
}

void VGASetColor(uint8_t index, uint8_t r, uint8_t g, uint8_t b) {
    outb(0x3C8, index);
    outb(0x3C9, r >> 2);
    outb(0x3C9, g >> 2);
    outb(0x3C9, b >> 2);
}

void VGALoadPalette(const VgaColor *colors, uint8_t start_index, size_t count) {
    if (!colors || count == 0) {
        return;
    }

    if ((size_t)start_index + count > VGA_PALETTE_SIZE) {
        count = VGA_PALETTE_SIZE - start_index;
    }

    outb(0x3C8, start_index);

    for (size_t i = 0; i < count; i++) {
        outb(0x3C9, colors[i].r >> 2);
        outb(0x3C9, colors[i].g >> 2);
        outb(0x3C9, colors[i].b >> 2);
    }
}

void VGAResetSystemPalette(void) {
    VGALoadPalette(SystemBasePallete, 0, 8);

    outb(0x3C8, 8);

    for (int i = 8; i < VGA_PALETTE_SIZE; i++) {
        uint8_t r = (uint8_t)(((i >> 5) & 0x07) * 36);
        uint8_t g = (uint8_t)(((i >> 2) & 0x07) * 36);
        uint8_t b = (uint8_t)((i & 0x03) * 85);
        outb(0x3C9, r >> 2);
        outb(0x3C9, g >> 2);
        outb(0x3C9, b >> 2);
    }
}

void VGASetFont(const VgaFont *font) {
    if (
        !font ||
        !font->glyphs ||
        font->char_count == 0 ||
        font->width == 0 ||
        font->height == 0
    ) {
        return;
    }

    active_font = font;
}

void VGAResetSystemFont(void) {
    active_font = &SystemBaseFont;
}

void VGAInit(void) {
    VGAEnterModeX320x240();
    VGAResetSystemPalette();
    VGAResetSystemFont();
    VGAClear(VGA_DRIVER_SYSTEM_COLOR_BLACK);
    VGAFlip();
}

void VGAClear(uint8_t color) {
    MemSet(backbuffer, color, sizeof(backbuffer));
}

void VGAFlip(void) {
    while (inb(0x3DA) & 0x08);
    while (!(inb(0x3DA) & 0x08));

    const size_t plane_bytes = (VGA_WIDTH * VGA_HEIGHT) / 4;

    for (uint8_t plane = 0; plane < 4; plane++) {
        outb(0x3C4, 0x02);
        outb(0x3C5, (uint8_t)(1u << plane));

        const uint8_t *src = &backbuffer[plane];
        volatile uint8_t *dst = vga_vram;

        for (size_t i = 0; i < plane_bytes; i++) {
            dst[i] = src[i * 4];
        }
    }
}

void VGAPutPixel(int x, int y, uint8_t color) {
    if ((unsigned)x >= VGA_WIDTH || (unsigned)y >= VGA_HEIGHT) {
        return;
    }

    backbuffer[y * VGA_WIDTH + x] = color;
}

void VGADrawRect(int x, int y, int w, int h, uint8_t color) {
    if (w <= 0 || h <= 0) {
        return;
    }

    // clip once against screen edges
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w > VGA_WIDTH) ? VGA_WIDTH : (x + w);
    int y1 = (y + h > VGA_HEIGHT) ? VGA_HEIGHT : (y + h);

    int clipped_w = x1 - x0;
    int clipped_h = y1 - y0;

    if (clipped_w <= 0 || clipped_h <= 0) {
        return;
    }

    // fill contiguous scanline spans directly
    uint8_t *row_ptr = &backbuffer[y0 * VGA_WIDTH + x0];
    
    for (int row = 0; row < clipped_h; row++) {
        MemSet(row_ptr, color, (size_t)clipped_w);
        row_ptr += VGA_WIDTH;
    }
}

void VGADrawChar(int x, int y, char c, uint8_t fg, uint8_t bg) {
    const VgaFont *f = active_font;
    uint8_t ch = (uint8_t)c;

    if (f->uppercase_only && ch >= 'a' && ch <= 'z') {
        ch -= 32;
    }

    if (ch < f->first_char || ch >= (uint8_t)(f->first_char + f->char_count)) {
        ch = ('?' >= f->first_char && '?' < f->first_char + f->char_count) ? '?' : f->first_char;
    }

    size_t bytes_per_row = (size_t)((f->width + 7) / 8);
    size_t glyph_stride = bytes_per_row * f->height;
    const uint8_t *glyph = f->glyphs + ((size_t)(ch - f->first_char) * glyph_stride);

    for (int row = 0; row < f->height; row++) {
        const uint8_t *row_bytes = glyph + (row * bytes_per_row);

        for (int col = 0; col < f->width; col++) {
            uint8_t bit = row_bytes[col >> 3] & (0x80 >> (col & 7));

            if (bit) {
                VGAPutPixel(x + col, y + row, fg);
            }
            else if (bg != VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT) {
                VGAPutPixel(x + col, y + row, bg);
            }
        }
    }
}

void VGADrawText(int x, int y, const char *str, uint8_t fg, uint8_t bg) {
    if (!str) {
        return;
    }

    int cursor_x = x;
    int cursor_y = y;
    int step_x = active_font->width;
    int step_y = active_font->height + 2;

    while (*str) {
        if (*str == '\n') {
            cursor_x = x;
            cursor_y += step_y;
        }
        else {
            VGADrawChar(cursor_x, cursor_y, *str, fg, bg);
            cursor_x += step_x;
        }

        str++;
    }
}

void VGADrawTextCentered(int cx, int cy, const char *str, uint8_t fg, uint8_t bg) {
    if (!str) {
        return;
    }

    int glyph_w = active_font->width;
    int glyph_h = active_font->height;
    int line_spacing = 2;

    // count total lines to center vertically around cy
    int line_count = 1;

    for (const char *p = str; *p; p++) {
        if (*p == '\n') line_count++;
    }

    int total_height = (line_count * glyph_h) + ((line_count - 1) * line_spacing);
    int cursor_y = cy - (total_height / 2);

    // draw each line centered horizontally around cx
    const char *line_start = str;

    while (1) {
        int line_len = 0;

        while (line_start[line_len] && line_start[line_len] != '\n') {
            line_len++;
        }

        int cursor_x = cx - ((line_len * glyph_w) / 2);

        for (int i = 0; i < line_len; i++) {
            VGADrawChar(cursor_x + (i * glyph_w), cursor_y, line_start[i], fg, bg);
        }

        if (line_start[line_len] == '\0') {
            break;
        }

        line_start += line_len + 1;
        cursor_y += glyph_h + line_spacing;
    }
}
