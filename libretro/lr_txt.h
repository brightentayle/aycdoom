//
// AYCDoom - libretro port of Crispy Doom
//
// Interface between the core and its textscreen backend (lr_txt.c).
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//

#ifndef LR_TXT_H
#define LR_TXT_H

#include <stdint.h>

// Size of the text screen image: 80x25 characters of 8x16 pixels.
#define TXT_LR_SCREEN_WIDTH  640
#define TXT_LR_SCREEN_HEIGHT 400

// Queues a key press: a Doom key code, with the character it types (or
// 0 if none).
void TXT_LR_PushEvent(int key, int typed);

// Queues a mouse button press: 0 left, 1 right, 2 middle, or the wheel.
#define TXT_LR_WHEEL_UP   3
#define TXT_LR_WHEEL_DOWN 4
void TXT_LR_PushMouseButton(int button);

// Moves the mouse to the given character cell.
void TXT_LR_SetMousePosition(int x, int y);

// Shows or hides the mouse cursor.
void TXT_LR_ShowMouse(int show);

// State of the modifier keys.
void TXT_LR_SetModifiers(int shift, int ctrl, int alt);

// Current time, for blinking characters.
void TXT_LR_SetTime(unsigned int ms);

// The XRGB8888 image drawn by TXT_UpdateScreen(), TXT_LR_SCREEN_WIDTH
// pixels per line.
const uint32_t *TXT_LR_GetFramebuffer(void);

// A screen of text out of setup (DOOM's ENDOOM, libretro.c): its 80x25
// characters and attributes, as the text screen holds them. Start it
// (false if it cannot be), draw it each frame (the mouse cursor hidden),
// ask whether a key or a button was pressed since, and end it.
int TXT_LR_StartScreen(const unsigned char *data);
void TXT_LR_DrawScreen(void);
int TXT_LR_ScreenKeyPressed(void);
void TXT_LR_EndScreen(void);

#endif
