#include <stdint.h>

#include "bootinfo.h"
#include "memory.h"
#include "syscall.h"
#include "vga_driver.h"
#include "loader.h"
#include "timer.h"
#include "keyboard.h"
#include "mouse.h"
#include "fs.h"
#include "user_lib.h"



static uint64_t SysExit(
    uint64_t exit_code,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    LoaderAbortActiveGame(LOADER_RESULT_OK, (int)exit_code);

    return 1;
}

static uint64_t SysVGAClear(
    uint64_t color_slot,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    VGAClear((uint8_t)color_slot);

    return 1;
}

static uint64_t SysVGAFlip(
    uint64_t a1,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {

    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    VGAFlip();

    return 1;
}

static uint64_t SysVGAPutPixel(
    uint64_t x,
    uint64_t y,
    uint64_t color,
    uint64_t a4,
    uint64_t a5
) {

    (void)a4;
    (void)a5;

    VGAPutPixel((int)x, (int)y, color);

    return 1;
}

static uint64_t SysVGADrawRect(
    uint64_t x,
    uint64_t y,
    uint64_t w,
    uint64_t h,
    uint64_t color
) {

    VGADrawRect((int)x, (int)y, (int)w, (int)h, (int)color);

    return 1;
}

static uint64_t SysVGADrawText(
    uint64_t x,
    uint64_t y,
    uint64_t str,
    uint64_t fg_color,
    uint64_t bg_color
) {
    const char *text = (const char*)(uintptr_t)str;

    if (!SyscallIsValidUserString(text, BOOT_INFO->game_size)) {
        return 0;
    }

    VGADrawText((int)x, (int)y, text, (uint8_t)fg_color, (uint8_t)bg_color);
    
    return 1;
}

static uint64_t SysVGADrawTextCentered(
    uint64_t cx,
    uint64_t cy,
    uint64_t str,
    uint64_t fg_color,
    uint64_t bg_color
) {
    const char *text = (const char*)(uintptr_t)str;

    if (!SyscallIsValidUserString(text, BOOT_INFO->game_size)) {
        return 0;
    }

    VGADrawTextCentered(
        (int)cx,
        (int)cy,
        text,
        (uint8_t)fg_color,
        (uint8_t)bg_color
    );

    return 1;
}

static uint64_t SysVGASetColor(
    uint64_t index,
    uint64_t r,
    uint64_t g,
    uint64_t b,
    uint64_t a5
) {
    (void)a5;

    VGASetColor((uint8_t)index, (uint8_t)r, (uint8_t)g, (uint8_t)b);

    return 1;
}

static uint64_t SysVGALoadPalette(
    uint64_t rgb_list_ptr,
    uint64_t start_idx,
    uint64_t count,
    uint64_t a4,
    uint64_t a5
) {
    (void)a4;
    (void)a5;

    size_t n = (size_t)count;
    const uint8_t *rgb = (const uint8_t *)(uintptr_t)rgb_list_ptr;

    if (n == 0 || n > VGA_PALETTE_SIZE || !SyscallIsValidUserPtr(rgb, n * 3)) {
        return 0;
    }

    for (size_t i = 0; i < n; i++) {
        uint8_t slot = (uint8_t)((start_idx + i) & 0xFF);
        VGASetColor(slot, rgb[i * 3 + 0], rgb[i * 3 + 1], rgb[i * 3 + 2]);
    }

    return 1;
}

static uint64_t SysVGAResetPalette(
    uint64_t a1,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    VGAResetSystemPalette();

    return 1;
}

static VgaFont ActiveUserFont;

static uint64_t SysVGASetFont(
    uint64_t width,
    uint64_t height,
    uint64_t first_char,
    uint64_t char_count,
    uint64_t glyphs_ptr
) {
    const uint8_t *glyphs = (const uint8_t *)(uintptr_t)glyphs_ptr;

    if (width == 0 || height == 0 || char_count == 0 || char_count > 256) {
        return 0;
    }

    size_t bytes_per_row = (size_t)((width + 7) / 8);
    size_t total_bytes   = bytes_per_row * (size_t)height * (size_t)char_count;

    if (!SyscallIsValidUserPtr(glyphs, total_bytes)) {
        return 0;
    }

    ActiveUserFont.width = (uint8_t)width;
    ActiveUserFont.height = (uint8_t)height;
    ActiveUserFont.first_char = (uint8_t)first_char;
    ActiveUserFont.char_count = (uint8_t)char_count;
    ActiveUserFont.glyphs = glyphs;

    VGASetFont(&ActiveUserFont);

    return 1;
}

static uint64_t SysVGAResetFont(
    uint64_t a1,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    VGAResetSystemFont();

    return 1;
}

static uint64_t SysTimerTicks(
    uint64_t a1,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    return TimerGetTicks();
}

static uint64_t SysTimerSleepMs(
    uint64_t ms,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    TimerSleepMs(ms);

    return 1;
}

static uint64_t SysKeyIsDown(
    uint64_t key,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    return KeyboardIsDown((KeyCode)key) ? 1 : 0;
}

static uint64_t SysKeyWasPressed(
    uint64_t key,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    return KeyboardWasPressed((KeyCode)key) ? 1 : 0;
}

static uint64_t SysKeyGetChar(
    uint64_t a1,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    return (uint64_t)(uint8_t)KeyboardGetChar();
}

static uint64_t SysMouseGetState(
    uint64_t out_list_ptr,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    int32_t *out = (int32_t*)(uintptr_t)out_list_ptr;

    if (!SyscallIsValidUserPtr(out, sizeof(int32_t) * 8)) {
        return 0;
    }

    MouseState st;
    MouseGetState(&st);

    out[0] = (int32_t)st.x;
    out[1] = (int32_t)st.y;
    out[2] = (int32_t)st.dx;
    out[3] = (int32_t)st.dy;
    out[4] = (int32_t)st.scroll;
    out[5] = st.left ? 1 : 0;
    out[6] = st.right ? 1 : 0;
    out[7] = st.middle ? 1 : 0;

    return 1;
}

static uint64_t SysMouseConsumeDelta(
    uint64_t dx_ptr,
    uint64_t dy_ptr,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a3;
    (void)a4;
    (void)a5;

    int dx = 0;
    int dy = 0;
    MouseConsumeDelta(&dx, &dy);

    int32_t *udx = (int32_t*)(uintptr_t)dx_ptr;
    int32_t *udy = (int32_t*)(uintptr_t)dy_ptr;

    if (udx && SyscallIsValidUserPtr(udx, sizeof(int32_t))) {
        *udx = (int32_t)dx;
    }

    if (udy && SyscallIsValidUserPtr(udy, sizeof(int32_t))) {
        *udy = (int32_t)dy;
    }

    return 1;
}

static uint64_t SysMouseConsumeScroll(
    uint64_t a1,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    return (uint64_t)(int64_t)MouseConsumeScroll();
}

static uint64_t SysMouseWasPressed(
    uint64_t btn,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    return MouseWasPressed((MouseButton)btn) ? 1 : 0;
}

static uint64_t SysMalloc(
    uint64_t size,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    return (uint64_t)(uintptr_t)GMalloc((size_t)size);
}

static uint64_t SysFree(
    uint64_t ptr,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    GFree((void *)(uintptr_t)ptr);

    return 1;
}

static uint64_t SysRealloc(
    uint64_t ptr,
    uint64_t new_size,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a3;
    (void)a4;
    (void)a5;

    return (uint64_t)(uintptr_t)GRealloc(
        (void *)(uintptr_t)ptr,
        (size_t)new_size
    );
}

static uint64_t SysFsAssetSize(
    uint64_t a1,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    return (uint64_t)FsGetActiveGameAssetSize();
}

static uint64_t SysFsReadAssets(
    uint64_t offset,
    uint64_t count,
    uint64_t dst_ptr,
    uint64_t a4,
    uint64_t a5
) {
    (void)a4;
    (void)a5;

    void *dst = (void *)(uintptr_t)dst_ptr;

    if (!SyscallIsValidUserPtr(dst, (size_t)count)) {
        return 0;
    }

    return FsReadActiveGameAssets(
        (size_t)offset,
        (size_t)count, dst
    ) ? 1 : 0;
}

static uint64_t SysFsSaveSize(
    uint64_t a1,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    return (uint64_t)FsGetActiveGameSaveSize();
}

static uint64_t SysFsReadSave(
    uint64_t offset,
    uint64_t count,
    uint64_t dst_ptr,
    uint64_t a4,
    uint64_t a5
) {
    (void)a4;
    (void)a5;

    void *dst = (void *)(uintptr_t)dst_ptr;

    if (!SyscallIsValidUserPtr(dst, (size_t)count)) {
        return 0;
    }

    return FsReadActiveGameSave(
        (size_t)offset,
        (size_t)count, dst
    ) ? 1 : 0;
}

static uint64_t SysFsWriteSave(
    uint64_t offset,
    uint64_t count,
    uint64_t src_ptr,
    uint64_t a4,
    uint64_t a5
) {
    (void)a4;
    (void)a5;

    const void *src = (const void *)(uintptr_t)src_ptr;

    if (!SyscallIsValidUserPtr(src, (size_t)count)) {
        return 0;
    }

    return FsWriteActiveGameSave(
        (size_t)offset,
        (size_t)count, src
    ) ? 1 : 0;
}

void UserLibInit(void) {
    RegisterSyscall(RB_SYS_EXIT, SysExit);
    RegisterSyscall(RB_SYS_VGA_CLEAR, SysVGAClear);
    RegisterSyscall(RB_SYS_VGA_FLIP, SysVGAFlip);
    RegisterSyscall(RB_SYS_VGA_PUT_PIXEL, SysVGAPutPixel);
    RegisterSyscall(RB_SYS_VGA_DRAW_RECT, SysVGADrawRect);
    RegisterSyscall(RB_SYS_VGA_DRAW_TEXT, SysVGADrawText);
    RegisterSyscall(RB_SYS_VGA_DRAW_TEXT_C, SysVGADrawTextCentered);
    RegisterSyscall(RB_SYS_VGA_SET_COLOR, SysVGASetColor);
    RegisterSyscall(RB_SYS_VGA_LOAD_PALETTE, SysVGALoadPalette);
    RegisterSyscall(RB_SYS_VGA_RESET_PALETTE, SysVGAResetPalette);
    RegisterSyscall(RB_SYS_VGA_SET_FONT, SysVGASetFont);
    RegisterSyscall(RB_SYS_VGA_RESET_FONT, SysVGAResetFont);

    RegisterSyscall(RB_SYS_TIMER_TICKS, SysTimerTicks);
    RegisterSyscall(RB_SYS_TIMER_SLEEP_MS, SysTimerSleepMs);

    RegisterSyscall(RB_SYS_KEY_IS_DOWN, SysKeyIsDown);
    RegisterSyscall(RB_SYS_KEY_WAS_PRESSED, SysKeyWasPressed);
    RegisterSyscall(RB_SYS_KEY_GET_CHAR, SysKeyGetChar);

    RegisterSyscall(RB_SYS_MOUSE_GET_STATE, SysMouseGetState);
    RegisterSyscall(RB_SYS_MOUSE_CONSUME_DLT, SysMouseConsumeDelta);
    RegisterSyscall(RB_SYS_MOUSE_CONSUME_SCR, SysMouseConsumeScroll);
    RegisterSyscall(RB_SYS_MOUSE_WAS_PRESSED, SysMouseWasPressed);

    RegisterSyscall(RB_SYS_MALLOC, SysMalloc);
    RegisterSyscall(RB_SYS_FREE, SysFree);
    RegisterSyscall(RB_SYS_REALLOC, SysRealloc);

    RegisterSyscall(RB_SYS_FS_ASSET_SIZE, SysFsAssetSize);
    RegisterSyscall(RB_SYS_FS_READ_ASSETS, SysFsReadAssets);
    RegisterSyscall(RB_SYS_FS_SAVE_SIZE, SysFsSaveSize);
    RegisterSyscall(RB_SYS_FS_READ_SAVE, SysFsReadSave);
    RegisterSyscall(RB_SYS_FS_WRITE_SAVE, SysFsWriteSave);
}
