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
#include "keyboard.h"
#include "idt.h"
#include "port_io.h"
#include "memory.h"

#define CHAR_BUF_SIZE 128

extern void Irq1KeyboardStub(void);

static volatile bool KeyDownState[KEY_COUNT];
static volatile bool KeyPressedEdge[KEY_COUNT];
static volatile bool ExtendedPrefix = false;

static volatile char CharRing[CHAR_BUF_SIZE];
static volatile uint32_t RingHead = 0;
static volatile uint32_t RingTail = 0;

// standard set 1 scancode (0x00..0x58)
static const KeyCode Set1BaseMap[128] = {
    [0x01] = KEY_ESCAPE,
    [0x02] = KEY_1, [0x03] = KEY_2, [0x04] = KEY_3, [0x05] = KEY_4, [0x06] = KEY_5,
    [0x07] = KEY_6, [0x08] = KEY_7, [0x09] = KEY_8, [0x0A] = KEY_9, [0x0B] = KEY_0,
    [0x0C] = KEY_MINUS, [0x0D] = KEY_EQUALS, [0x0E] = KEY_BACKSPACE, [0x0F] = KEY_TAB,
    [0x10] = KEY_Q, [0x11] = KEY_W, [0x12] = KEY_E, [0x13] = KEY_R, [0x14] = KEY_T,
    [0x15] = KEY_Y, [0x16] = KEY_U, [0x17] = KEY_I, [0x18] = KEY_O, [0x19] = KEY_P,
    [0x1A] = KEY_LBRACKET, [0x1B] = KEY_RBRACKET, [0x1C] = KEY_ENTER, [0x1D] = KEY_LCTRL,
    [0x1E] = KEY_A, [0x1F] = KEY_S, [0x20] = KEY_D, [0x21] = KEY_F, [0x22] = KEY_G,
    [0x23] = KEY_H, [0x24] = KEY_J, [0x25] = KEY_K, [0x26] = KEY_L,
    [0x27] = KEY_SEMICOLON, [0x28] = KEY_APOSTROPHE, [0x29] = KEY_GRAVE,
    [0x2A] = KEY_LSHIFT, [0x2B] = KEY_BACKSLASH,
    [0x2C] = KEY_Z, [0x2D] = KEY_X, [0x2E] = KEY_C, [0x2F] = KEY_V, [0x30] = KEY_B,
    [0x31] = KEY_N, [0x32] = KEY_M, [0x33] = KEY_COMMA, [0x34] = KEY_PERIOD,
    [0x35] = KEY_SLASH, [0x36] = KEY_RSHIFT, [0x38] = KEY_LALT, [0x39] = KEY_SPACE,
    [0x3B] = KEY_F1, [0x3C] = KEY_F2, [0x3D] = KEY_F3, [0x3E] = KEY_F4,
    [0x3F] = KEY_F5, [0x40] = KEY_F6, [0x41] = KEY_F7, [0x42] = KEY_F8,
    [0x43] = KEY_F9, [0x44] = KEY_F10, [0x57] = KEY_F11, [0x58] = KEY_F12,
};

// KeyCode -> unshifted ASCII
static const char KeyToAsciiNormal[KEY_COUNT] = {
    [KEY_ENTER] = '\n', [KEY_SPACE] = ' ', [KEY_BACKSPACE] = '\b', [KEY_TAB] = '\t',
    [KEY_A] = 'a', [KEY_B] = 'b', [KEY_C] = 'c', [KEY_D] = 'd', [KEY_E] = 'e',
    [KEY_F] = 'f', [KEY_G] = 'g', [KEY_H] = 'h', [KEY_I] = 'i', [KEY_J] = 'j',
    [KEY_K] = 'k', [KEY_L] = 'l', [KEY_M] = 'm', [KEY_N] = 'n', [KEY_O] = 'o',
    [KEY_P] = 'p', [KEY_Q] = 'q', [KEY_R] = 'r', [KEY_S] = 's', [KEY_T] = 't',
    [KEY_U] = 'u', [KEY_V] = 'v', [KEY_W] = 'w', [KEY_X] = 'x', [KEY_Y] = 'y',
    [KEY_Z] = 'z',
    [KEY_0] = '0', [KEY_1] = '1', [KEY_2] = '2', [KEY_3] = '3', [KEY_4] = '4',
    [KEY_5] = '5', [KEY_6] = '6', [KEY_7] = '7', [KEY_8] = '8', [KEY_9] = '9',
    [KEY_MINUS] = '-', [KEY_EQUALS] = '=', [KEY_LBRACKET] = '[', [KEY_RBRACKET] = ']',
    [KEY_SEMICOLON] = ';', [KEY_APOSTROPHE] = '\'', [KEY_GRAVE] = '`',
    [KEY_BACKSLASH] = '\\', [KEY_COMMA] = ',', [KEY_PERIOD] = '.', [KEY_SLASH] = '/',
};

// KeyCode -> shifted ASCII
static const char KeyToAsciiShift[KEY_COUNT] = {
    [KEY_ENTER] = '\n', [KEY_SPACE] = ' ', [KEY_BACKSPACE] = '\b', [KEY_TAB] = '\t',
    [KEY_A] = 'A', [KEY_B] = 'B', [KEY_C] = 'C', [KEY_D] = 'D', [KEY_E] = 'E',
    [KEY_F] = 'F', [KEY_G] = 'G', [KEY_H] = 'H', [KEY_I] = 'I', [KEY_J] = 'J',
    [KEY_K] = 'K', [KEY_L] = 'L', [KEY_M] = 'M', [KEY_N] = 'N', [KEY_O] = 'O',
    [KEY_P] = 'P', [KEY_Q] = 'Q', [KEY_R] = 'R', [KEY_S] = 'S', [KEY_T] = 'T',
    [KEY_U] = 'U', [KEY_V] = 'V', [KEY_W] = 'W', [KEY_X] = 'X', [KEY_Y] = 'Y',
    [KEY_Z] = 'Z',
    [KEY_0] = ')', [KEY_1] = '!', [KEY_2] = '@', [KEY_3] = '#', [KEY_4] = '$',
    [KEY_5] = '%', [KEY_6] = '^', [KEY_7] = '&', [KEY_8] = '*', [KEY_9] = '(',
    [KEY_MINUS] = '_', [KEY_EQUALS] = '+', [KEY_LBRACKET] = '{', [KEY_RBRACKET] = '}',
    [KEY_SEMICOLON] = ':', [KEY_APOSTROPHE] = '"', [KEY_GRAVE] = '~',
    [KEY_BACKSLASH] = '|', [KEY_COMMA] = '<', [KEY_PERIOD] = '>', [KEY_SLASH] = '?',
};

static KeyCode TranslateExtendedScancode(uint8_t code) {
    switch (code) {
        case 0x48: return KEY_UP;
        case 0x50: return KEY_DOWN;
        case 0x4B: return KEY_LEFT;
        case 0x4D: return KEY_RIGHT;
        default: return KEY_NONE;
    }
}

static void PushAsciiChar(char c) {
    if (c == '\0') {
        return;
    }

    uint32_t next_head = (RingHead + 1) % CHAR_BUF_SIZE;

    if (next_head != RingTail) {
        CharRing[RingHead] = c;
        RingHead = next_head;
    }
}

void KeyboardIrqHandler(void) {
    uint8_t scancode = inb(PS2_DATA_PORT);

    if (scancode == 0xE0) {
        ExtendedPrefix = true;
        PicSendEoi(1);
        return;
    }

    bool is_release = (scancode & 0x80) != 0;
    uint8_t code = scancode & 0x7F;

    KeyCode key = ExtendedPrefix ? TranslateExtendedScancode(code) : Set1BaseMap[code];
    ExtendedPrefix = false;

    if (key != KEY_NONE && key < KEY_COUNT) {
        if (is_release) {
            KeyDownState[key] = false;
        }

        else {
            // only trigger edge event on initial press (ignores hardware typematic repeat)
            
            if (!KeyDownState[key]) {
                KeyPressedEdge[key] = true;
            }

            KeyDownState[key] = true;

            bool shift = KeyDownState[KEY_LSHIFT] || KeyDownState[KEY_RSHIFT];
            char ch = shift ? KeyToAsciiShift[key] : KeyToAsciiNormal[key];
            PushAsciiChar(ch);
        }
    }

    PicSendEoi(1);
}

void KeyboardClearState(void) {
    MemSet((void*)KeyDownState, 0, sizeof(KeyDownState));
    MemSet((void*)KeyPressedEdge, 0, sizeof(KeyPressedEdge));
    ExtendedPrefix = false;
    RingHead = 0;
    RingTail = 0;
}

void KeyboardInit(void) {
    KeyboardClearState();

    // flush any stale bytes sitting in the PS/2 output buffer
    while (inb(PS2_STATUS_PORT) & 0x01) {
        (void)inb(PS2_DATA_PORT);
    }

    // register IRQ1 handler on IDT vector 33 and unmask IRQ1 on master PIC
    IdtSetGate(
        IRQ1_KBD_VECTOR,
        (void *)Irq1KeyboardStub,
        IDT_GATE_INTERRUPT
    );
    PicUnmaskIrq(1);
}

bool KeyboardIsDown(KeyCode key) {
    if (key <= KEY_NONE || key >= KEY_COUNT) {
        return false;
    }

    return KeyDownState[key];
}

bool KeyboardWasPressed(KeyCode key) {
    if (key <= KEY_NONE || key >= KEY_COUNT) {
        return false;
    }

    if (KeyPressedEdge[key]) {
        KeyPressedEdge[key] = false;
        return true;
    }

    return false;
}

char KeyboardGetChar(void) {
    if (RingHead == RingTail) {
        return '\0';
    }

    char ch = CharRing[RingTail];
    RingTail = (RingTail + 1) % CHAR_BUF_SIZE;
    return ch;
}