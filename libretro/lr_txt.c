//
// AYCDoom - libretro port of Crispy Doom
//
// Text mode emulation for the textscreen library (replaces
// textscreen/txt_sdl.c), used by crispy-doom-setup inside the core.
//
// The 80x25 text screen is drawn with the textscreen 8x16 font into a
// 640x400 framebuffer that the core hands to the frontend. Input is not
// read here: the core's setup glue (lr_setup.c) reads the frontend's
// keyboard, mouse and gamepad each frame and queues the events.
//
// Copyright(C) 2005-2014 Simon Howard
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

#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "doomkeys.h"

#include "txt_main.h"
#include "txt_utf8.h"
#include "lr_txt.h"

typedef struct
{
    const char *name;
    const uint8_t *data;
    unsigned int w;
    unsigned int h;
} txt_font_t;

#include "fonts/normal.h"
#include "fonts/codepage.h"

#define arrlen(array) (sizeof(array) / sizeof(*array))

// Time between character blinks in ms
#define BLINK_PERIOD 250

static const txt_font_t *font = &normal_font;

static unsigned char *screendata;
static uint32_t framebuffer[TXT_LR_SCREEN_WIDTH * TXT_LR_SCREEN_HEIGHT];

static const uint32_t ega_colors[16] =
{
    0x000000,          // 0: Black
    0x0000aa,          // 1: Blue
    0x00aa00,          // 2: Green
    0x00aaaa,          // 3: Cyan
    0xaa0000,          // 4: Red
    0xaa00aa,          // 5: Magenta
    0xaa5500,          // 6: Brown
    0xaaaaaa,          // 7: Grey
    0x555555,          // 8: Dark grey
    0x5555ff,          // 9: Bright blue
    0x55ff55,          // 10: Bright green
    0x55ffff,          // 11: Bright cyan
    0xff5555,          // 12: Bright red
    0xff55ff,          // 13: Bright magenta
    0xffff55,          // 14: Yellow
    0xffffff,          // 15: Bright white
};

static uint32_t palette[16];

// Current input mode.
static txt_input_mode_t input_mode = TXT_INPUT_NORMAL;

// Queued input events.
#define EVENT_QUEUE_SIZE 64

typedef struct
{
    int key;     // Doom key code, or TXT_MOUSE_* button, or 0 for motion
    int typed;   // character typed (shift applied), or 0
} txt_lr_event_t;

static txt_lr_event_t event_queue[EVENT_QUEUE_SIZE];
static unsigned int event_head, event_tail;

static int mouse_x, mouse_y;          // character cell under the mouse
static int show_mouse;                // draw the mouse cursor
static int modifiers[TXT_NUM_MODIFIERS];
static unsigned int time_ms;          // for blinking characters

// Unicode key mapping; see codepage.h.
static const short code_page_to_unicode[] = CODE_PAGE_TO_UNICODE;

// String names of keys.
static const struct {
    int key;
    const char *name;
} key_names[] = KEY_NAMES_ARRAY;

// Names of keys that KEY_NAMES_ARRAY lacks (the SDL build gets them from
// SDL, but its names for these are too long and fall back to "??").
static const struct {
    int key;
    const char *name;
} extra_key_names[] = {
    { KEYP_0, "NUM0" }, { KEYP_1, "NUM1" }, { KEYP_2, "NUM2" },
    { KEYP_3, "NUM3" }, { KEYP_4, "NUM4" }, { KEYP_6, "NUM6" },
    { KEYP_7, "NUM7" }, { KEYP_8, "NUM8" }, { KEYP_9, "NUM9" },
    { KEYP_DIVIDE, "NUM/" }, { KEYP_MULTIPLY, "NUM*" },
    { KEYP_MINUS, "NUM-" }, { KEYP_PLUS, "NUM+" },
    { KEYP_ENTER, "NUMENT" }, { KEYP_PERIOD, "NUM." },
    { KEYP_EQUALS, "NUM=" }, { KEY_NONUSBACKSLASH, "\\" },
};

int TXT_Init(void)
{
    memcpy(palette, ega_colors, sizeof(palette));

    free(screendata);
    screendata = malloc(TXT_SCREEN_W * TXT_SCREEN_H * 2);

    if (screendata == NULL)
    {
        return 0;
    }

    memset(screendata, 0, TXT_SCREEN_W * TXT_SCREEN_H * 2);
    memset(framebuffer, 0, sizeof(framebuffer));

    event_head = event_tail = 0;
    input_mode = TXT_INPUT_NORMAL;
    show_mouse = 0;
    memset(modifiers, 0, sizeof(modifiers));

    return 1;
}

void TXT_Shutdown(void)
{
    free(screendata);
    screendata = NULL;
}

void TXT_SetColor(txt_color_t color, int r, int g, int b)
{
    if ((unsigned int) color < arrlen(palette))
    {
        palette[color] = ((uint32_t) (r & 0xff) << 16)
                       | ((uint32_t) (g & 0xff) << 8)
                       | (uint32_t) (b & 0xff);
    }
}

unsigned char *TXT_GetScreenData(void)
{
    return screendata;
}

static void UpdateCharacter(int x, int y)
{
    const uint8_t *p;
    unsigned char character;
    unsigned int bit;
    uint32_t *s, *s1;
    uint32_t fgc, bgc;
    int bg, fg;
    unsigned int x1, y1;

    p = &screendata[(y * TXT_SCREEN_W + x) * 2];
    character = p[0];

    fg = p[1] & 0xf;
    bg = (p[1] >> 4) & 0xf;

    if (bg & 0x8)
    {
        // blinking

        bg &= ~0x8;

        if (((time_ms / BLINK_PERIOD) % 2) == 0)
        {
            fg = bg;
        }
    }

    fgc = palette[fg];
    bgc = palette[bg];

    // The mouse cursor is drawn by inverting the character cell, like
    // DOS mouse drivers did in text mode.
    if (show_mouse && x == mouse_x && y == mouse_y)
    {
        fgc ^= 0xffffff;
        bgc ^= 0xffffff;
    }

    p = &font->data[(character * font->w * font->h) / 8];
    bit = 0;

    s = framebuffer + (y * font->h * TXT_LR_SCREEN_WIDTH) + (x * font->w);

    for (y1 = 0; y1 < font->h; ++y1)
    {
        s1 = s;

        for (x1 = 0; x1 < font->w; ++x1)
        {
            *s1++ = (*p & (1 << bit)) ? fgc : bgc;

            ++bit;
            if (bit == 8)
            {
                ++p;
                bit = 0;
            }
        }

        s += TXT_LR_SCREEN_WIDTH;
    }
}

static int LimitToRange(int val, int min, int max)
{
    if (val < min)
    {
        return min;
    }
    else if (val > max)
    {
        return max;
    }
    else
    {
        return val;
    }
}

void TXT_UpdateScreenArea(int x, int y, int w, int h)
{
    int x1, y1;
    int x_end;
    int y_end;

    if (screendata == NULL)
    {
        return;
    }

    x_end = LimitToRange(x + w, 0, TXT_SCREEN_W);
    y_end = LimitToRange(y + h, 0, TXT_SCREEN_H);
    x = LimitToRange(x, 0, TXT_SCREEN_W);
    y = LimitToRange(y, 0, TXT_SCREEN_H);

    for (y1 = y; y1 < y_end; ++y1)
    {
        for (x1 = x; x1 < x_end; ++x1)
        {
            UpdateCharacter(x1, y1);
        }
    }
}

void TXT_UpdateScreen(void)
{
    TXT_UpdateScreenArea(0, 0, TXT_SCREEN_W, TXT_SCREEN_H);
}

void TXT_GetMousePosition(int *x, int *y)
{
    // While the mouse is not in use, it hovers over nothing.
    if (!show_mouse)
    {
        *x = -1;
        *y = -1;
        return;
    }

    *x = mouse_x;
    *y = mouse_y;
}

signed int TXT_GetChar(void)
{
    while (event_tail != event_head)
    {
        txt_lr_event_t ev = event_queue[event_tail];

        event_tail = (event_tail + 1) % EVENT_QUEUE_SIZE;

        if (ev.key <= 0)
        {
            continue;
        }

        // Mouse buttons are the same in every mode.
        if (ev.key >= TXT_MOUSE_BASE)
        {
            return ev.key;
        }

        switch (input_mode)
        {
            case TXT_INPUT_RAW:
            case TXT_INPUT_NORMAL:
                return ev.key;

            case TXT_INPUT_TEXT:
                // Typed characters, plus the few keys that text input
                // boxes need.
                if (ev.key == KEY_ESCAPE || ev.key == KEY_BACKSPACE
                 || ev.key == KEY_ENTER)
                {
                    return ev.key;
                }
                if (ev.typed > 0)
                {
                    return TXT_UNICODE_TO_KEY(ev.typed);
                }
                break;
        }
    }

    return -1;
}

int TXT_GetModifierState(txt_modifier_t mod)
{
    if ((unsigned int) mod < TXT_NUM_MODIFIERS)
    {
        return modifiers[mod];
    }

    return 0;
}

int TXT_UnicodeCharacter(unsigned int c)
{
    unsigned int i;

    // Check the code page mapping to see if this character maps
    // to anything.

    for (i = 0; i < arrlen(code_page_to_unicode); ++i)
    {
        if (code_page_to_unicode[i] == c)
        {
            return i;
        }
    }

    return -1;
}

static const char *NameForKey(int key)
{
    unsigned int i;

    // Overrides purely for aesthetical reasons, so that default
    // window accelerator keys match those of setup.exe.
    switch (key)
    {
        case KEY_ESCAPE: return "ESC";
        case KEY_ENTER:  return "ENTER";
        default:
            break;
    }

    for (i = 0; i < arrlen(key_names); ++i)
    {
        if (key_names[i].key == key)
        {
            return key_names[i].name;
        }
    }

    for (i = 0; i < arrlen(extra_key_names); ++i)
    {
        if (extra_key_names[i].key == key)
        {
            return extra_key_names[i].name;
        }
    }

    return NULL;
}

void TXT_GetKeyDescription(int key, char *buf, size_t buf_len)
{
    const char *keyname;
    int i;

    keyname = NameForKey(key);

    if (keyname != NULL)
    {
        TXT_StringCopy(buf, keyname, buf_len);

        // Key description should be all-uppercase to match setup.exe.
        for (i = 0; buf[i] != '\0'; ++i)
        {
            buf[i] = toupper((unsigned char) buf[i]);
        }
    }
    else if (key > ' ' && key < 0x7f)
    {
        // Other printable keys are shown as their character.
        TXT_snprintf(buf, buf_len, "%c", toupper(key));
    }
    else
    {
        TXT_snprintf(buf, buf_len, "??%i", key);
    }
}

// The core runs setup one frame at a time and never waits for events.
void TXT_Sleep(int timeout)
{
    (void) timeout;
}

void TXT_SetInputMode(txt_input_mode_t mode)
{
    input_mode = mode;
}

void TXT_SetWindowTitle(const char *title)
{
    (void) title;
}

//
// Interface to the core (lr_txt.h)
//

void TXT_LR_PushEvent(int key, int typed)
{
    unsigned int next = (event_head + 1) % EVENT_QUEUE_SIZE;

    if (next == event_tail)
    {
        // Queue full: drop the event.
        return;
    }

    event_queue[event_head].key = key;
    event_queue[event_head].typed = typed;
    event_head = next;
}

void TXT_LR_PushMouseButton(int button)
{
    static const int buttons[] =
    {
        TXT_MOUSE_LEFT,
        TXT_MOUSE_RIGHT,
        TXT_MOUSE_MIDDLE,
        TXT_MOUSE_SCROLLUP,
        TXT_MOUSE_SCROLLDOWN,
    };

    if (button >= 0 && button < (int) arrlen(buttons))
    {
        TXT_LR_PushEvent(buttons[button], 0);
    }
}

void TXT_LR_SetMousePosition(int x, int y)
{
    x = LimitToRange(x, 0, TXT_SCREEN_W - 1);
    y = LimitToRange(y, 0, TXT_SCREEN_H - 1);

    // The screen is redrawn every frame, so motion needs no event.
    mouse_x = x;
    mouse_y = y;
}

void TXT_LR_ShowMouse(int show)
{
    show_mouse = show;
}

void TXT_LR_SetModifiers(int shift, int ctrl, int alt)
{
    modifiers[TXT_MOD_SHIFT] = shift != 0;
    modifiers[TXT_MOD_CTRL] = ctrl != 0;
    modifiers[TXT_MOD_ALT] = alt != 0;
}

void TXT_LR_SetTime(unsigned int ms)
{
    time_ms = ms;
}

const uint32_t *TXT_LR_GetFramebuffer(void)
{
    return framebuffer;
}

int TXT_LR_StartScreen(const unsigned char *data)
{
    if (!TXT_Init())
    {
        return 0;
    }

    memcpy(screendata, data, TXT_SCREEN_W * TXT_SCREEN_H * 2);

    return 1;
}

void TXT_LR_DrawScreen(void)
{
    show_mouse = 0;
    TXT_UpdateScreen();
}

int TXT_LR_ScreenKeyPressed(void)
{
    return TXT_GetChar() >= 0;
}

void TXT_LR_EndScreen(void)
{
    TXT_Shutdown();
}

// Safe string functions.

void TXT_StringCopy(char *dest, const char *src, size_t dest_len)
{
    if (dest_len < 1)
    {
        return;
    }

    dest[dest_len - 1] = '\0';
    strncpy(dest, src, dest_len - 1);
}

void TXT_StringConcat(char *dest, const char *src, size_t dest_len)
{
    size_t offset;

    offset = strlen(dest);
    if (offset > dest_len)
    {
        offset = dest_len;
    }

    TXT_StringCopy(dest + offset, src, dest_len - offset);
}

// Safe, portable vsnprintf().
int TXT_vsnprintf(char *buf, size_t buf_len, const char *s, va_list args)
{
    int result;

    if (buf_len < 1)
    {
        return 0;
    }

    // Windows (and other OSes?) has a vsnprintf() that doesn't always
    // append a trailing \0. So we must do it, and write into a buffer
    // that is one byte shorter; otherwise this function is unsafe.
    result = vsnprintf(buf, buf_len, s, args);

    // If truncated, change the final char in the buffer to a \0.
    // A negative result indicates a truncated buffer on Windows.
    if (result < 0 || (size_t) result >= buf_len)
    {
        buf[buf_len - 1] = '\0';
        result = buf_len - 1;
    }

    return result;
}

// Safe, portable snprintf().
int TXT_snprintf(char *buf, size_t buf_len, const char *s, ...)
{
    va_list args;
    int result;
    va_start(args, s);
    result = TXT_vsnprintf(buf, buf_len, s, args);
    va_end(args);
    return result;
}
