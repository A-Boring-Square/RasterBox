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
#include "mouse.h"
#include "idt.h"
#include "port_io.h"
#include "vga_driver.h"
#include "memory.h"

#define PS2_DATA_PORT    0x60
#define PS2_STATUS_PORT  0x64
#define PS2_CMD_PORT     0x64

extern void Irq12MouseStub(void);

static volatile int CursorX = VGA_DISPLAY_CENTER_WIDTH;
static volatile int CursorY = VGA_DISPLAY_CENTER_HEIGHT;
static volatile int DeltaX = 0;
static volatile int DeltaY = 0;
static volatile int ScrollDelta = 0;

static volatile bool ButtonDown[MOUSE_BTN_COUNT];
static volatile bool ButtonPressedEdge[MOUSE_BTN_COUNT];

// 3 for standard PS/2 mouse, 4 when IntelliMouse scroll wheel is active
static uint8_t PacketSize = 3;
static uint8_t PacketCycle = 0;
static uint8_t PacketBytes[4];

static void Ps2WaitWrite(void) {
    uint32_t timeout = 100000;
    while (timeout-- && (inb(PS2_STATUS_PORT) & 0x02));
}

static void Ps2WaitRead(void) {
    uint32_t timeout = 100000;
    while (timeout-- && !(inb(PS2_STATUS_PORT) & 0x01));
}

static void MouseWriteCommand(uint8_t cmd) {
    Ps2WaitWrite();
    // tell PS/2 controller next byte goes to auxiliary mouse
    outb(PS2_CMD_PORT, 0xD4);
    Ps2WaitWrite();
    outb(PS2_DATA_PORT, cmd);
}

static uint8_t MouseReadData(void) {
    Ps2WaitRead();
    return inb(PS2_DATA_PORT);
}

static void MouseSetSampleRate(uint8_t rate) {
    MouseWriteCommand(0xF3); // set sample rate command
    (void)MouseReadData(); // 0xFA ACK
    MouseWriteCommand(rate);
    (void)MouseReadData(); // 0xFA ACK
}

void MouseIrqHandler(void) {
    uint8_t status = inb(PS2_STATUS_PORT);

    // bit 0 = output buffer full, bit 5 = byte came from auxiliary PS/2 mouse
    if ((status & 0x21) != 0x21) {
        PicSendEoi(12);
        return;
    }

    uint8_t data = inb(PS2_DATA_PORT);

    // byte 0 of a PS/2 mouse packet always has bit 3 set
    if (PacketCycle == 0 && !(data & 0x08)) {
        PicSendEoi(12);
        return;
    }

    PacketBytes[PacketCycle++] = data;

    if (PacketCycle == PacketSize) {
        PacketCycle = 0;

        uint8_t flags = PacketBytes[0];

        // discard packet if X or Y overflow bits (bits 6 or 7) are set
        if (!(flags & 0xC0)) {
            int rel_x = (int)PacketBytes[1] - ((flags & 0x10) ? 256 : 0);
            int rel_y = (int)PacketBytes[2] - ((flags & 0x20) ? 256 : 0);

            // PS/2 Y axis is bottom-up (+Y is up), invert for screen coordinates (+Y is down)
            rel_y = -rel_y;

            DeltaX += rel_x;
            DeltaY += rel_y;

            int new_x = CursorX + rel_x;
            int new_y = CursorY + rel_y;

            if (new_x < 0) {
                new_x = 0;
            }

            if (new_x >= VGA_WIDTH) {
                new_x = VGA_WIDTH - 1;
            }

            if (new_y < 0){
                new_y = 0;
            }

            if (new_y >= VGA_HEIGHT) {
                new_y = VGA_HEIGHT - 1;
            }

            CursorX = new_x;
            CursorY = new_y;

            bool btns[MOUSE_BTN_COUNT] = {
                (flags & 0x01) != 0, // Left
                (flags & 0x02) != 0, // Right
                (flags & 0x04) != 0, // Middle
            };

            for (int i = 0; i < MOUSE_BTN_COUNT; i++) {
                if (btns[i] && !ButtonDown[i]) {
                    ButtonPressedEdge[i] = true;
                }

                ButtonDown[i] = btns[i];
            }

            // byte 3 (signed 4 bit Z axis in IntelliMouse mode):
            // positive = scroll down, negative = scroll up
            if (PacketSize == 4) {
                int8_t z = (int8_t)PacketBytes[3];
                // sign extend lower 4 bits (handles both 4 bit and 8 bit signed wheel reports)
                if (z & 0x08) {
                    z |= (int8_t)0xF0;
                
                }
                
                else {
                    z &= 0x07;
                }
            
                ScrollDelta += (int)z;
            }
        }
    }

    PicSendEoi(12);
}

void MouseClearState(void) {
    CursorX = VGA_DISPLAY_CENTER_WIDTH;
    CursorY = VGA_DISPLAY_CENTER_HEIGHT;
    DeltaX = 0;
    DeltaY = 0;
    ScrollDelta = 0;
    PacketCycle = 0;
    MemSet((void *)ButtonDown, 0, sizeof(ButtonDown));
    MemSet((void *)ButtonPressedEdge, 0, sizeof(ButtonPressedEdge));
}

void MouseInit(void) {
    MouseClearState();

    // enable auxiliary PS/2 device (mouse port)
    Ps2WaitWrite();
    outb(PS2_CMD_PORT, 0xA8);

    // enable IRQ12 in the PS/2 Controller Configuration Byte
    Ps2WaitWrite();
    outb(PS2_CMD_PORT, 0x20); // read command byte
    Ps2WaitRead();
    uint8_t config = inb(PS2_DATA_PORT);
    config |= (1u << 1); // enable IRQ12 (bit 1)
    config &= ~(1u << 5); // enable mouse clock (clear bit 5)

    Ps2WaitWrite();
    outb(PS2_CMD_PORT, 0x60); // write command byte
    Ps2WaitWrite();
    outb(PS2_DATA_PORT, config);

    // reset mouse to defaults (0xF6)
    MouseWriteCommand(0xF6);
    (void)MouseReadData(); // 0xFA ACK

    // IntelliMouse scroll wheel detection sequence (sample rates 200 -> 100 -> 80)
    MouseSetSampleRate(200);
    MouseSetSampleRate(100);
    MouseSetSampleRate(80);

    MouseWriteCommand(0xF2); // get device ID
    (void)MouseReadData(); // 0xFA ACK
    uint8_t mouse_id = MouseReadData();

    // device ID 3 (or 4) indicates 4 byte IntelliMouse scroll wheel packets are enabled
    PacketSize = (mouse_id == 3 || mouse_id == 4) ? 4 : 3;

    // enable data reporting (0xF4)
    MouseWriteCommand(0xF4);
    (void)MouseReadData(); // 0xFA ACK

    // register IRQ12 (vector 44) and unmask slave PIC cascade (IRQ2) + IRQ12
    IdtSetGate(
        IRQ12_MOUSE_VECTOR,
        (void *)Irq12MouseStub,
        IDT_GATE_INTERRUPT
    );
    PicUnmaskIrq(2);
    PicUnmaskIrq(12);
}

void MouseGetState(MouseState *out_state) {
    if (!out_state) {
        return;
    }

    out_state->x = CursorX;
    out_state->y = CursorY;
    out_state->dx = DeltaX;
    out_state->dy = DeltaY;
    out_state->scroll = ScrollDelta;
    out_state->left = ButtonDown[MOUSE_BTN_LEFT];
    out_state->right = ButtonDown[MOUSE_BTN_RIGHT];
    out_state->middle = ButtonDown[MOUSE_BTN_MIDDLE];
}

int MouseGetX(void) {
    return CursorX;
}

int MouseGetY(void) {
    return CursorY;
}

void MouseConsumeDelta(int *out_dx, int *out_dy) {
    if (out_dx) {
        *out_dx = DeltaX;
    }

    if (out_dy) {
        *out_dy = DeltaY;
    }

    DeltaX = 0;
    DeltaY = 0;
}

int MouseConsumeScroll(void) {
    int scroll = ScrollDelta;
    ScrollDelta = 0;
    return scroll;
}

bool MouseIsDown(MouseButton btn) {
    if (btn < 0 || btn >= MOUSE_BTN_COUNT) {
        return false;
    }

    return ButtonDown[btn];
}

bool MouseWasPressed(MouseButton btn) {
    if (btn < 0 || btn >= MOUSE_BTN_COUNT) {
        return false;
    }

    if (ButtonPressedEdge[btn]) {
        ButtonPressedEdge[btn] = false;
        return true;
    }

    return false;
}
