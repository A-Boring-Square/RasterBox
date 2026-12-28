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



#define IRQ12_MOUSE_VECTOR  44

typedef enum {
    MOUSE_BTN_LEFT = 0,
    MOUSE_BTN_RIGHT = 1,
    MOUSE_BTN_MIDDLE = 2,
    MOUSE_BTN_COUNT
} MouseButton;

typedef struct {
    int x; // clamped screen X (0 .. VGA_WIDTH - 1)
    int y; // clamped screen Y (0 .. VGA_HEIGHT - 1)
    int dx; // accumulated relative X delta
    int dy; // accumulated relative Y delta
    int scroll; // Accumulated scroll wheel delta (+ = down, - = up)
    bool left; // left button physically held
    bool right; // right button physically held
    bool middle; // middle button physically held
} MouseState;

/*
enable the auxiliary PS/2 mouse device, negotiate IntelliMouse scroll wheel mode
if supported, register IRQ12 on IDT vector 44, and unmask IRQ2 + IRQ12 on the PIC
*/
void MouseInit(void);

/*
copy the current mouse coordinates, deltas, scroll value, and button states into `out_state`
*/
void MouseGetState(MouseState *out_state);

/*
returns current clamped X coordinate (0 .. 319)
*/
int MouseGetX(void);

/*
returns current clamped Y coordinate (0 .. 239)
*/
int MouseGetY(void);

/*
read and reset accumulated relative movement deltas (`dx`, `dy`) since last call
*/
void MouseConsumeDelta(int *out_dx, int *out_dy);

/*
read and reset accumulated scroll wheel ticks since last call
(positive = scrolled down, negative = scrolled up)
*/
int MouseConsumeScroll(void);

/*
returns true while the specified mouse button is physically held down
*/
bool MouseIsDown(MouseButton btn);

/*
returns true once when a mouse button transitions from up to down
*/
bool MouseWasPressed(MouseButton btn);

/*
re center the cursor at (160, 120) and clear all button states, deltas, and scroll ticks
*/
void MouseClearState(void);
