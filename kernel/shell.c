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
#include <stdbool.h>

#include "shell.h"
#include "loader.h"
#include "vga_driver.h"
#include "keyboard.h"
#include "mouse.h"
#include "timer.h"
#include "fs.h"
#include "memory.h"
#include "ata_driver.h"
#include "port_io.h"

#define VISIBLE_ROWS 7
#define LIST_START_X 14
#define LIST_START_Y 46
#define LIST_WIDTH 282
#define ROW_HEIGHT 21

// scrollbar geometry (right of game list when game_count > VISIBLE_ROWS)
#define SCROLLBAR_X 300
#define SCROLLBAR_Y LIST_START_Y
#define SCROLLBAR_W 6
#define SCROLLBAR_H ((VISIBLE_ROWS * ROW_HEIGHT) - 2)

// top banner button hitboxes
#define QUIT_BTN_X 262
#define QUIT_BTN_Y 11
#define QUIT_BTN_W 48
#define QUIT_BTN_H 16

#define TAB_BTN_X 148
#define TAB_BTN_Y 11
#define TAB_BTN_W 108
#define TAB_BTN_H 16

static void UintToStr(uint64_t val, char *buf) {
    char tmp[24];
    int i = 0;

    if (val == 0) {
        buf[0] = '0';
        buf[1] = '\0';
        return;
    }

    while (val > 0) {
        tmp[i++] = (char)('0' + (val % 10));
        val /= 10;
    }

    int j = 0;

    while (i > 0) {
        buf[j++] = tmp[--i];
    }

    buf[j] = '\0';
}

static void StrAppend(char *dst, const char *src, size_t max_len) {
    size_t d = 0;

    while (dst[d] && d < max_len - 1) {
        d++;
    }

    size_t s = 0;

    while (src[s] && d < max_len - 1) {
        dst[d++] = src[s++];
    }

    dst[d] = '\0';
}

static void SystemShutdown(void) {
    __asm__ volatile ("cli");

    VGAClear(VGA_DRIVER_SYSTEM_COLOR_BLACK);
    VGADrawTextCentered(
        VGA_DISPLAY_CENTER_WIDTH,
        VGA_DISPLAY_CENTER_HEIGHT - 10,
        "Shutting down RasterBox...",
        VGA_DRIVER_SYSTEM_COLOR_GOLD,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );
    VGAFlip();

    // QEMU & Bochs ACPI PM1a_CNT soft power off ports
    outw(0x604, 0x2000);
    outw(0xB004, 0x2000);
    outw(0x4004, 0x3400); // VirtualBox ACPI shutdown port

    // fallback screen for real hardware without ACPI soft off
    VGAClear(VGA_DRIVER_SYSTEM_COLOR_BLACK);
    VGADrawTextCentered(
        VGA_DISPLAY_CENTER_WIDTH,
        VGA_DISPLAY_CENTER_HEIGHT - 10,
        "It is now safe to turn off",
        VGA_DRIVER_SYSTEM_COLOR_GOLD,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );
    VGADrawTextCentered(
        VGA_DISPLAY_CENTER_WIDTH,
        VGA_DISPLAY_CENTER_HEIGHT + 8,
        "Your RasterBox system",
        VGA_DRIVER_SYSTEM_COLOR_WHITE,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );
    VGAFlip();

    while (1) {
        __asm__ volatile ("cli; hlt");
    }
}

// pixel Cursor (8x8 arrow sprite)
static const uint8_t CursorBitmap[8][8] = {
    {1,0,0,0,0,0,0,0},
    {1,1,0,0,0,0,0,0},
    {1,2,1,0,0,0,0,0},
    {1,2,2,1,0,0,0,0},
    {1,2,2,2,1,0,0,0},
    {1,2,2,1,1,1,0,0},
    {1,2,1,0,0,0,0,0},
    {1,1,0,0,0,0,0,0},
};

static void DrawCursor(int mx, int my) {
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            uint8_t px = CursorBitmap[r][c];

            if (px == 1) {
                VGAPutPixel(mx + c, my + r, VGA_DRIVER_SYSTEM_COLOR_BLACK);
            }

            else if (px == 2) {
                VGAPutPixel(mx + c, my + r, VGA_DRIVER_SYSTEM_COLOR_WHITE);
            }
        }
    }
}

static bool IsPointInRect(int px, int py, int rx, int ry, int rw, int rh) {
    return (px >= rx && px < (rx + rw) && py >= ry && py < (ry + rh));
}

static void DrawHeaderAndFrame(bool show_sysinfo, int mx, int my) {
    VGADrawRect(4, 4, VGA_WIDTH - 8, 2, VGA_DRIVER_SYSTEM_COLOR_CYAN);
    VGADrawRect(
        4,
        VGA_HEIGHT - 6,
        VGA_WIDTH - 8,
        2,
        VGA_DRIVER_SYSTEM_COLOR_CYAN
    );
    VGADrawRect(4, 4, 2, VGA_HEIGHT - 8, VGA_DRIVER_SYSTEM_COLOR_CYAN);
    VGADrawRect(
        VGA_WIDTH - 6,
        4,
        2,
        VGA_HEIGHT - 8,
        VGA_DRIVER_SYSTEM_COLOR_CYAN
    );

    VGADrawRect(6, 6, VGA_WIDTH - 12, 26, VGA_DRIVER_SYSTEM_COLOR_SLATE);
    VGADrawText(
        14,
        15,
        "RasterBox",
        VGA_DRIVER_SYSTEM_COLOR_GOLD,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );

    bool tab_hover = IsPointInRect(
        mx,
        my,
        TAB_BTN_X,
        TAB_BTN_Y,
        TAB_BTN_W,
        TAB_BTN_H
    );
    const char *tab_label = show_sysinfo ? "[TAB:Games]" : "[TAB:Info]";
    VGADrawText(
        TAB_BTN_X + 12,
        15,
        tab_label,
        tab_hover ? VGA_DRIVER_SYSTEM_COLOR_WHITE : VGA_DRIVER_SYSTEM_COLOR_CYAN,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );

    bool quit_hover = IsPointInRect(
        mx,
        my,
        QUIT_BTN_X,
        QUIT_BTN_Y,
        QUIT_BTN_W,
        QUIT_BTN_H
    );

    if (quit_hover) {
        VGADrawRect(
            QUIT_BTN_X,
            QUIT_BTN_Y,
            QUIT_BTN_W,
            QUIT_BTN_H,
            VGA_DRIVER_SYSTEM_COLOR_RED
        );
    }
    VGADrawText(
        QUIT_BTN_X,
        15,
        "[Quit]",
        quit_hover ? VGA_DRIVER_SYSTEM_COLOR_WHITE : VGA_DRIVER_SYSTEM_COLOR_RED,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );
}

static void DrawScrollbar(uint32_t game_count, uint32_t scroll_offset) {
    if (game_count <= VISIBLE_ROWS) {
        return;
    }

    // track background
    VGADrawRect(
        SCROLLBAR_X,
        SCROLLBAR_Y,
        SCROLLBAR_W,
        SCROLLBAR_H,
        VGA_DRIVER_SYSTEM_COLOR_SLATE
    );

    // proportional thumb height (minimum 12px so it's always easy to see/click)
    int thumb_h = (SCROLLBAR_H * VISIBLE_ROWS) / (int)game_count;

    if (thumb_h < 12) {
        thumb_h = 12;
    }

    uint32_t max_scroll = game_count - VISIBLE_ROWS;
    int travel = SCROLLBAR_H - thumb_h;
    int thumb_y = SCROLLBAR_Y + (int)((scroll_offset * (uint32_t)travel) / max_scroll);

    VGADrawRect(
        SCROLLBAR_X + 1,
        thumb_y,
        SCROLLBAR_W - 2,
        thumb_h,
        VGA_DRIVER_SYSTEM_COLOR_GOLD
    );
}

static void DrawSystemInfoView(void) {
    char line[48];
    char num[24];

    VGADrawTextCentered(
        VGA_DISPLAY_CENTER_WIDTH, 52,
        "System Diagnostics",
        VGA_DRIVER_SYSTEM_COLOR_GOLD,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );

    // kernel heap free KB
    line[0] = '\0';
    StrAppend(line, "Kernel Heap: ", sizeof(line));
    UintToStr((KernelHeapFreeBytes() + 512) / 1024, num);
    StrAppend(line, num, sizeof(line));
    StrAppend(line, " / 32768 KB", sizeof(line));
    VGADrawText(24, 76, line, VGA_DRIVER_SYSTEM_COLOR_WHITE, VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT);

    // game heap free KB
    line[0] = '\0';
    StrAppend(line, "Game Heap:   ", sizeof(line));
    UintToStr((GameHeapFreeBytes() + 512) / 1024, num);
    StrAppend(line, num, sizeof(line));
    StrAppend(line, " / 16384 KB", sizeof(line));
    VGADrawText(
        24,
        92,
        line,
        VGA_DRIVER_SYSTEM_COLOR_WHITE,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );

    // ATA disk capacity
    const AtaDrive *drv = AtaGetDriveInfo();
    line[0] = '\0';
    StrAppend(line, "Storage:     ", sizeof(line));

    if (drv && drv->present) {
        UintToStr((drv->total_sectors * 512ULL) / (1024 * 1024), num);
        StrAppend(line, num, sizeof(line));
        StrAppend(line, " MB (ATA PIO)", sizeof(line));
    }

    else {
        StrAppend(line, "No Drive", sizeof(line));
    }

    VGADrawText(
        24,
        108,
        line,
        VGA_DRIVER_SYSTEM_COLOR_GREEN,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );

    // installed cartridges
    line[0] = '\0';
    StrAppend(line, "Cartridges:  ", sizeof(line));
    UintToStr(FsGetGameCount(), num);
    StrAppend(line, num, sizeof(line));
    VGADrawText(
        24,
        124,
        line,
        VGA_DRIVER_SYSTEM_COLOR_CYAN,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );

    // uptime
    line[0] = '\0';
    StrAppend(line, "Uptime:      ", sizeof(line));
    UintToStr(TimerGetSeconds(), num);
    StrAppend(line, num, sizeof(line));
    StrAppend(line, " SEC", sizeof(line));
    VGADrawText(
        24,
        140,
        line,
        VGA_DRIVER_SYSTEM_COLOR_WHITE,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );

    VGADrawTextCentered(
        VGA_DISPLAY_CENTER_WIDTH, 206,
        "PRESS TAB OR ESC TO RETURN",
        VGA_DRIVER_SYSTEM_COLOR_GOLD,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );
}

static void ShowStatusBanner(const char *title, const char *subtitle, uint8_t title_color) {
    VGAClear(VGA_DRIVER_SYSTEM_COLOR_BLACK);
    VGADrawRect(
        24,
        86,
        VGA_WIDTH - 48,
        68,
        VGA_DRIVER_SYSTEM_COLOR_SLATE
    );
    VGADrawTextCentered(
        VGA_DISPLAY_CENTER_WIDTH,
        108,
        title,
        title_color,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );
    VGADrawTextCentered(
        VGA_DISPLAY_CENTER_WIDTH,
        130,
        subtitle,
        VGA_DRIVER_SYSTEM_COLOR_WHITE,
        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
    );
    VGAFlip();
}

static void IntToStr(int val, char *buf) {
    if (val < 0) {
        buf[0] = '-';
        // cast to uint64_t before negating to safely handle INT_MIN
        uint64_t abs_val = (uint64_t)(-(int64_t)val);
        UintToStr(abs_val, buf + 1);
    }

    else {
        UintToStr((uint64_t)val, buf);
    }
}


static void OnGameSelected(uint32_t index) {
    const RasterMetaEntry *meta = FsGetMetaEntry(index);

    if (!meta) {
        return;
    }

    ShowStatusBanner(
        "Loading cartridge...",
        meta->title,
        VGA_DRIVER_SYSTEM_COLOR_GOLD
    );

    RasterGameBlockHeader header;

    if (!FsLoadGame(index, &header)) {
        ShowStatusBanner(
            "LOAD FAILED",
            "Invalid or corrupt cartridge and/or file system",
            VGA_DRIVER_SYSTEM_COLOR_RED
        );
        TimerSleepMs(1500);
        return;
    }

    ShowStatusBanner(
        "Cartridge Loaded",
        meta->title,
        VGA_DRIVER_SYSTEM_COLOR_GREEN
    );
    TimerSleepMs(800);

    int exit_code = 0;
    LoaderResult res = LoaderRunGame(&exit_code);

    char sub_msg[48] = "Exit code: ";
    char code_buf[16];
    IntToStr(exit_code, code_buf);
    StrAppend(sub_msg, code_buf, sizeof(sub_msg));

    if (res == LOADER_RESULT_FAULTED) {
        ShowStatusBanner(
            "CARTRIDGE CRASHED",
            sub_msg,
            VGA_DRIVER_SYSTEM_COLOR_RED
        );
        TimerSleepMs(1500);
    }

    else if (exit_code != 0) {
        ShowStatusBanner(
            "Cartridge exited with non zero exit code",
            sub_msg,
            VGA_DRIVER_SYSTEM_COLOR_GOLD
        );
        TimerSleepMs(1200);
    }
}

void StartGraphicalShell(void) {
    VGAResetSystemPalette();
    VGAResetSystemFont();
    KeyboardClearState();
    MouseClearState();

    uint32_t selected = 0;
    uint32_t scroll_offset = 0;
    int last_mx = MouseGetX();
    int last_my = MouseGetY();
    bool show_sysinfo = false;
    uint64_t frame = 0;

    while (1) {
        uint32_t game_count = FsGetGameCount();
        if (selected >= game_count && game_count > 0) {
            selected = game_count - 1;
        }

        int mx = MouseGetX();
        int my = MouseGetY();
        bool mouse_moved = (mx != last_mx || my != last_my);
        last_mx = mx;
        last_my = my;

        bool left_clicked = MouseWasPressed(MOUSE_BTN_LEFT);
        bool left_held = MouseIsDown(MOUSE_BTN_LEFT);
        int scroll = MouseConsumeScroll();

        // quit button mouse click or 'Q' shortcut
        if (
            (
                left_clicked &&
                IsPointInRect(
                    mx,
                    my,
                    QUIT_BTN_X,
                    QUIT_BTN_Y,
                    QUIT_BTN_W,
                    QUIT_BTN_H
                )
            ) ||
            KeyboardWasPressed(KEY_Q)
        ) {
            SystemShutdown();
        }

        // toggle diagnostics view
        if (
            KeyboardWasPressed(KEY_TAB) ||
            (show_sysinfo && KeyboardWasPressed(KEY_ESCAPE))
        ) {
            show_sysinfo = !show_sysinfo;
        }

        // top right tab button mouse hit test
        if (
            left_clicked &&
            IsPointInRect(
                mx,
                my,
                TAB_BTN_X,
                TAB_BTN_Y,
                TAB_BTN_W,
                TAB_BTN_H
            )
        ) {
            show_sysinfo = !show_sysinfo;
            left_clicked = false;
        }

        if (!show_sysinfo && game_count > 0) {
            uint32_t max_scroll = (game_count > VISIBLE_ROWS) ? (game_count - VISIBLE_ROWS) : 0;

            // mouse wheel scrolls the viewport directly and keeps selection visible
            if (scroll != 0 && max_scroll > 0) {
                int new_scroll = (int)scroll_offset + scroll;
                if (new_scroll < 0) new_scroll = 0;
                if (new_scroll > (int)max_scroll) new_scroll = (int)max_scroll;
                scroll_offset = (uint32_t)new_scroll;

                if (selected < scroll_offset) {
                    selected = scroll_offset;
                } else if (selected >= scroll_offset + VISIBLE_ROWS) {
                    selected = scroll_offset + VISIBLE_ROWS - 1;
                }
            }

            // clicking or dragging on the scrollbar track jumps scroll_offset
            if (left_held && max_scroll > 0 &&
                IsPointInRect(mx, my, SCROLLBAR_X - 2, SCROLLBAR_Y, SCROLLBAR_W + 4, SCROLLBAR_H)) {
                int rel_y = my - SCROLLBAR_Y;
                if (rel_y < 0) rel_y = 0;
                if (rel_y >= SCROLLBAR_H) rel_y = SCROLLBAR_H - 1;

                scroll_offset = ((uint32_t)rel_y * (max_scroll + 1)) / (uint32_t)SCROLLBAR_H;
                if (scroll_offset > max_scroll) {
                    scroll_offset = max_scroll;
                }

                if (selected < scroll_offset) {
                    selected = scroll_offset;
                } else if (selected >= scroll_offset + VISIBLE_ROWS) {
                    selected = scroll_offset + VISIBLE_ROWS - 1;
                }
            }

            // keyboard navigation (moves selection and auto scrolls viewport)
            if (KeyboardWasPressed(KEY_UP) || KeyboardWasPressed(KEY_W)) {
                selected = (selected == 0) ? (game_count - 1) : (selected - 1);
                if (selected < scroll_offset) {
                    scroll_offset = selected;
                } else if (selected >= scroll_offset + VISIBLE_ROWS) {
                    scroll_offset = selected - VISIBLE_ROWS + 1;
                }
            }

            if (KeyboardWasPressed(KEY_DOWN) || KeyboardWasPressed(KEY_S)) {
                selected = (selected + 1) % game_count;
                if (selected < scroll_offset) {
                    scroll_offset = selected;
                } else if (selected >= scroll_offset + VISIBLE_ROWS) {
                    scroll_offset = selected - VISIBLE_ROWS + 1;
                }
            }

            // mouse hover
            // (only when cursor actually moves so keyboard/wheel scroll isn't overridden)
            // & click
            for (
                uint32_t row = 0; row < VISIBLE_ROWS &&
                (scroll_offset + row) < game_count; row++
            ) {
                int row_y = LIST_START_Y + (int)(row * ROW_HEIGHT);

                if (mx >= LIST_START_X && mx < (LIST_START_X + LIST_WIDTH) &&
                    my >= row_y && my < (row_y + ROW_HEIGHT - 2)) {
                    if (mouse_moved || left_clicked) {
                        selected = scroll_offset + row;
                    }

                    if (left_clicked) {
                        OnGameSelected(selected);
                    }
                }
            }

            // keyboard launch
            if (KeyboardWasPressed(KEY_ENTER) || KeyboardWasPressed(KEY_SPACE)) {
                OnGameSelected(selected);
            }
        }

        VGAClear(VGA_DRIVER_SYSTEM_COLOR_BLACK);
        DrawHeaderAndFrame(show_sysinfo, mx, my);

        if (show_sysinfo) {
            DrawSystemInfoView();
        }
        else if (game_count == 0) {
            VGADrawTextCentered(
                VGA_DISPLAY_CENTER_WIDTH,
                VGA_DISPLAY_CENTER_HEIGHT - 10,
                "NO CARTRIDGES INSTALLED",
                VGA_DRIVER_SYSTEM_COLOR_RED,
                VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
            );
            VGADrawTextCentered(
                VGA_DISPLAY_CENTER_WIDTH,
                VGA_DISPLAY_CENTER_HEIGHT + 10,
                "Use mkfs.py to add games",
                VGA_DRIVER_SYSTEM_COLOR_WHITE,
                VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
            );
        }
        else {
            // Header line with current position counter (e.g. "SELECT CARTRIDGE: 1/12")
            char header_str[40] = "SELECT CARTRIDGE: ";
            char num_buf[16];
            UintToStr(selected + 1, num_buf);
            StrAppend(header_str, num_buf, sizeof(header_str));
            StrAppend(header_str, "/", sizeof(header_str));
            UintToStr(game_count, num_buf);
            StrAppend(header_str, num_buf, sizeof(header_str));

            VGADrawText(
                LIST_START_X,
                35,
                header_str,
                VGA_DRIVER_SYSTEM_COLOR_GREEN,
                VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
            );

            for (
                uint32_t row = 0; row < VISIBLE_ROWS &&
                (scroll_offset + row) < game_count; row++
            ) {
                uint32_t idx = scroll_offset + row;
                const RasterMetaEntry *meta = FsGetMetaEntry(idx);

                if (!meta) {
                    continue;
                }

                int row_y = LIST_START_Y + (int)(row * ROW_HEIGHT);
                bool is_sel = (idx == selected);

                if (is_sel) {
                    VGADrawRect(
                        LIST_START_X,
                        row_y,
                        LIST_WIDTH,
                        ROW_HEIGHT - 2,
                        VGA_DRIVER_SYSTEM_COLOR_SLATE
                    );
                    VGADrawRect(
                        LIST_START_X,
                        row_y,
                        3,
                        ROW_HEIGHT - 2,
                        VGA_DRIVER_SYSTEM_COLOR_GOLD
                    );
                    VGADrawText(
                        LIST_START_X + 8,
                        row_y + 6,
                        ">",
                        VGA_DRIVER_SYSTEM_COLOR_GOLD,
                        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
                    );
                }

                uint8_t title_col = is_sel
                    ? VGA_DRIVER_SYSTEM_COLOR_GOLD
                    : VGA_DRIVER_SYSTEM_COLOR_WHITE;

                VGADrawText(
                    LIST_START_X + 20,
                    row_y + 6,
                    meta->title,
                    title_col,
                    VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
                );

                // right aligned author tag
                int author_len = 0;
                while (meta->author[author_len]) author_len++;
                int author_x = (LIST_START_X + LIST_WIDTH - 6) - (author_len * 8);

                if (author_x > LIST_START_X + 140) {
                    VGADrawText(
                        author_x,
                        row_y + 6,
                        meta->author,
                        VGA_DRIVER_SYSTEM_COLOR_CYAN,
                        VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
                    );
                }
            }

            DrawScrollbar(game_count, scroll_offset);

            // bottom arcade prompt bar
            if ((frame / 30) % 2 == 0) {
                VGADrawTextCentered(
                    VGA_DISPLAY_CENTER_WIDTH, VGA_HEIGHT - 18,
                    "ENTER / CLICK TO START",
                    VGA_DRIVER_SYSTEM_COLOR_GOLD,
                    VGA_DRIVER_SYSTEM_COLOR_TRANSPARENT
                );
            }
        }

        DrawCursor(mx, my);
        VGAFlip();
        frame++;
    }
}
