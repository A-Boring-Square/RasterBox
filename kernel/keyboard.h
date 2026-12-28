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



// PS/2 controller I/O ports
#define PS2_DATA_PORT 0x60
#define PS2_STATUS_PORT 0x64
#define PS2_CMD_PORT 0x64

// virtual key codes (normalized across standard & 0xE0 extended set 1 scancodes)
typedef enum {
    KEY_NONE = 0,

    // control & navigation
    KEY_ESCAPE,
    KEY_ENTER,
    KEY_SPACE,
    KEY_BACKSPACE,
    KEY_TAB,

    // arrow keys (0xE0 extended)
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,

    // modifiers
    KEY_LSHIFT,
    KEY_RSHIFT,
    KEY_LCTRL,
    KEY_LALT,

    // letters
    KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G,
    KEY_H, KEY_I, KEY_J, KEY_K, KEY_L, KEY_M, KEY_N,
    KEY_O, KEY_P, KEY_Q, KEY_R, KEY_S, KEY_T, KEY_U,
    KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z,

    // top row digits
    KEY_0, KEY_1, KEY_2, KEY_3, KEY_4,
    KEY_5, KEY_6, KEY_7, KEY_8, KEY_9,

    // common symbols & function Keys
    KEY_MINUS,
    KEY_EQUALS,
    KEY_LBRACKET,
    KEY_RBRACKET,
    KEY_SEMICOLON,
    KEY_APOSTROPHE,
    KEY_GRAVE,
    KEY_BACKSLASH,
    KEY_COMMA,
    KEY_PERIOD,
    KEY_SLASH,

    KEY_F1, KEY_F2, KEY_F3, KEY_F4,
    KEY_F5, KEY_F6, KEY_F7, KEY_F8,
    KEY_F9, KEY_F10, KEY_F11, KEY_F12,

    KEY_COUNT
} KeyCode;

/*
flush the PS/2 controller buffer, unmask IRQ1 on the 8259 PIC,
and register the keyboard interrupt handler on IDT vector 33
*/
void KeyboardInit(void);

/*
returns true while the specified key is physically held down
*/
bool KeyboardIsDown(KeyCode key);

/*
returns true once when a key transitions from up to down (consumes the edge)
ideal for single-step arcade menu navigation and pause toggles
*/
bool KeyboardWasPressed(KeyCode key);

/*
pop the next typed ASCII character from the input ring buffer,
or return '\0' if no character is queued
*/
char KeyboardGetChar(void);

/*
clear all held key states and flush the ASCII character queue
(useful when transitioning between the arcade menu and a game)
*/
void KeyboardClearState(void);
