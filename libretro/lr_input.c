//
// AYCDoom - libretro port of Crispy Doom
//
// Input implementation (replaces src/i_input.c and src/i_joystick.c).
//
// Player one plays with both of these at once:
//
//  * The gamepad: the RetroPad of port 1, the only device type the core
//    announces ("Port 1 Device Type": Gamepad, or None to leave it out).
//    Every game action sits on a RetroPad button and carries an input
//    descriptor, so actions are rebound in the frontend's Controls menu.
//    Sticks drive Crispy Doom's analog joystick code (movement, turning,
//    looking).
//
//  * The keyboard and the mouse, whatever the device type of port 1,
//    using Crispy Doom's own key and mouse button bindings (default.cfg /
//    crispy-doom.cfg). The core option Input > Keyboard and Mouse
//    Controls turns them off. The frontend hands them to a core whatever
//    device type its port has: the device type only decides how the
//    frontend remaps a port's controls. Only player one reads them.
//
// The keys that gamepad buttons press (Run, Center View, Toggle Always
// Run) are shared with the keyboard: a key is up only when neither holds
// it.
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

#include <stdlib.h>
#include <string.h>

#include "crispy.h"
#include "d_event.h"
#include "doomkeys.h"
#include "doomtype.h"
#include "i_input.h"
#include "i_joystick.h"
#include "i_system.h"
#include "i_timer.h"
#include "i_video.h"
#include "m_config.h"
#include "m_controls.h"
#include "m_fixed.h"
#include "m_misc.h"

#include "d_split.h"
#include "lr_private.h"
#include "lr_txt.h"

// From src/doom/g_game.c: a joyb_speed value at or above this means
// "always run" is enabled.
#define DOOM_MAX_JOY_BUTTONS 20

// Defined in src/doom/m_menu.c
extern boolean menuactive;

static retro_input_poll_t input_poll_cb;
static retro_input_state_t input_state_cb;
static boolean have_bitmasks;

// The gamepad (port 1 is not "None") and the keyboard and mouse (core
// option) as last applied.
static boolean pad_enabled = true;
static boolean kbm_enabled = true;

lr_input_options_t lr_input_options =
{
    15, false, true,
    // L2: Run, R2: unmapped, L3: Toggle Always Run, R3: unmapped
    { LR_PADACT_RUN, LR_PADACT_UNMAPPED,
      LR_PADACT_TOGGLE_ALWAYS_RUN, LR_PADACT_UNMAPPED },
};

//
// Variables of the SDL input module, bound to the configuration file.
//

// Disallow mouse and joystick movement to cause forward/backward
// motion.  Specified with the '-novert' command line parameter.
// This is an int to allow saving to config file
int novert = 1; // [crispy]

// If true, keyboard mapping is ignored, like in Vanilla Doom.
int vanilla_keyboard_mapping = true;

// Mouse acceleration
float mouse_acceleration = 2.0;
int mouse_threshold = 10;
// [crispy]
float mouse_acceleration_y = 1.0;
int mouse_threshold_y = 0;
int mouse_y_invert = 0;

int runcentering = 1; // [crispy]

// If true, I_StartTextInput() has been called, and we are populating
// the data3 field of ev_keydown events.
static boolean text_input_enabled = true;

//
// Variables of the SDL joystick module. The gamepad layout of the core is
// fixed (rebinding happens in the frontend), but the values are kept so
// that a configuration file shared with the SDL build is not altered.
//

static int usejoystick = 0;
static int use_gamepad = 0;
static int gamepad_type = 0;
static char *joystick_guid = "";
static int joystick_index = -1;
static int joystick_x_axis = 0;
static int joystick_x_invert = 0;
static int joystick_y_axis = 1;
static int joystick_y_invert = 0;
static int joystick_strafe_axis = -1;
static int joystick_strafe_invert = 0;
static int joystick_look_axis = -1;
static int joystick_look_invert = 0;
static int joystick_x_dead_zone = 33;
static int joystick_y_dead_zone = 33;
static int joystick_strafe_dead_zone = 33;
static int joystick_look_dead_zone = 33;
static int joystick_physical_buttons[NUM_VIRTUAL_BUTTONS] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16
};

int use_analog = 1; // [crispy] use analog by default
int joystick_turn_sensitivity = 10;
int joystick_move_sensitivity = 10;
int joystick_look_sensitivity = 10;

// ---------------------------------------------------------------------
// Keyboard
// ---------------------------------------------------------------------

// Lookup table for mapping ASCII characters to their equivalent when
// shift is pressed on a US layout keyboard (from src/i_input.c, as found
// in the original Doom sources).
static const char shiftxform[] =
{
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10,
    11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
    21, 22, 23, 24, 25, 26, 27, 28, 29, 30,
    31, ' ', '!', '"', '#', '$', '%', '&',
    '"', // shift-'
    '(', ')', '*', '+',
    '<', // shift-,
    '_', // shift--
    '>', // shift-.
    '?', // shift-/
    ')', // shift-0
    '!', // shift-1
    '@', // shift-2
    '#', // shift-3
    '$', // shift-4
    '%', // shift-5
    '^', // shift-6
    '&', // shift-7
    '*', // shift-8
    '(', // shift-9
    ':',
    ':', // shift-;
    '<',
    '+', // shift-=
    '>', '?', '@',
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N',
    'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
    '[', // shift-[
    '!', // shift-backslash - OH MY GOD DOES WATCOM SUCK
    ']', // shift-]
    '"', '_',
    '\'', // shift-`
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N',
    'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
    '{', '|', '}', '~', 127
};

typedef struct
{
    unsigned retrok;
    int key;
} keymap_t;

// Libretro key -> Doom key, the libretro equivalent of the scancode
// translation table used by the SDL build (doomkeys.h).
static const keymap_t keymap[] =
{
    { RETROK_a, 'a' }, { RETROK_b, 'b' }, { RETROK_c, 'c' }, { RETROK_d, 'd' },
    { RETROK_e, 'e' }, { RETROK_f, 'f' }, { RETROK_g, 'g' }, { RETROK_h, 'h' },
    { RETROK_i, 'i' }, { RETROK_j, 'j' }, { RETROK_k, 'k' }, { RETROK_l, 'l' },
    { RETROK_m, 'm' }, { RETROK_n, 'n' }, { RETROK_o, 'o' }, { RETROK_p, 'p' },
    { RETROK_q, 'q' }, { RETROK_r, 'r' }, { RETROK_s, 's' }, { RETROK_t, 't' },
    { RETROK_u, 'u' }, { RETROK_v, 'v' }, { RETROK_w, 'w' }, { RETROK_x, 'x' },
    { RETROK_y, 'y' }, { RETROK_z, 'z' },

    { RETROK_1, '1' }, { RETROK_2, '2' }, { RETROK_3, '3' }, { RETROK_4, '4' },
    { RETROK_5, '5' }, { RETROK_6, '6' }, { RETROK_7, '7' }, { RETROK_8, '8' },
    { RETROK_9, '9' }, { RETROK_0, '0' },

    { RETROK_RETURN,       KEY_ENTER },
    { RETROK_ESCAPE,       KEY_ESCAPE },
    { RETROK_BACKSPACE,    KEY_BACKSPACE },
    { RETROK_TAB,          KEY_TAB },
    { RETROK_SPACE,        ' ' },
    { RETROK_MINUS,        KEY_MINUS },
    { RETROK_EQUALS,       KEY_EQUALS },
    { RETROK_LEFTBRACKET,  '[' },
    { RETROK_RIGHTBRACKET, ']' },
    { RETROK_BACKSLASH,    '\\' },
    { RETROK_SEMICOLON,    ';' },
    { RETROK_QUOTE,        '\'' },
    { RETROK_BACKQUOTE,    '`' },
    { RETROK_COMMA,        ',' },
    { RETROK_PERIOD,       '.' },
    { RETROK_SLASH,        '/' },
    { RETROK_CAPSLOCK,     KEY_CAPSLOCK },

    { RETROK_F1,  KEY_F1 },  { RETROK_F2,  KEY_F2 },  { RETROK_F3,  KEY_F3 },
    { RETROK_F4,  KEY_F4 },  { RETROK_F5,  KEY_F5 },  { RETROK_F6,  KEY_F6 },
    { RETROK_F7,  KEY_F7 },  { RETROK_F8,  KEY_F8 },  { RETROK_F9,  KEY_F9 },
    { RETROK_F10, KEY_F10 }, { RETROK_F11, KEY_F11 }, { RETROK_F12, KEY_F12 },

    { RETROK_PRINT,     KEY_PRTSCR },
    { RETROK_SCROLLOCK, KEY_SCRLCK },
    { RETROK_PAUSE,     KEY_PAUSE },
    { RETROK_INSERT,    KEY_INS },
    { RETROK_HOME,      KEY_HOME },
    { RETROK_PAGEUP,    KEY_PGUP },
    { RETROK_DELETE,    KEY_DEL },
    { RETROK_END,       KEY_END },
    { RETROK_PAGEDOWN,  KEY_PGDN },
    { RETROK_RIGHT,     KEY_RIGHTARROW },
    { RETROK_LEFT,      KEY_LEFTARROW },
    { RETROK_DOWN,      KEY_DOWNARROW },
    { RETROK_UP,        KEY_UPARROW },

    { RETROK_NUMLOCK,     KEY_NUMLOCK },
    { RETROK_KP_DIVIDE,   KEYP_DIVIDE },
    { RETROK_KP_MULTIPLY, KEYP_MULTIPLY },
    { RETROK_KP_MINUS,    KEYP_MINUS },
    { RETROK_KP_PLUS,     KEYP_PLUS },
    { RETROK_KP_ENTER,    KEYP_ENTER },
    { RETROK_KP1, KEYP_1 }, { RETROK_KP2, KEYP_2 }, { RETROK_KP3, KEYP_3 },
    { RETROK_KP4, KEYP_4 }, { RETROK_KP5, KEYP_5 }, { RETROK_KP6, KEYP_6 },
    { RETROK_KP7, KEYP_7 }, { RETROK_KP8, KEYP_8 }, { RETROK_KP9, KEYP_9 },
    { RETROK_KP0, KEYP_0 },
    { RETROK_KP_PERIOD,   KEYP_PERIOD },
    { RETROK_KP_EQUALS,   KEYP_EQUALS },
    { RETROK_OEM_102,     KEY_NONUSBACKSLASH },

    // Both control and shift keys map to a single Doom key.
    { RETROK_LCTRL,  KEY_RCTRL },
    { RETROK_RCTRL,  KEY_RCTRL },
    { RETROK_LSHIFT, KEY_RSHIFT },
    { RETROK_RSHIFT, KEY_RSHIFT },
    { RETROK_LALT,   KEY_LALT },
    { RETROK_RALT,   KEY_RALT },
};

#define NUM_DOOM_KEYS 256

static boolean keydown[NUM_DOOM_KEYS];

// Key repeat for menus (navigation, text entry), like the operating
// system key repeat seen by the SDL build.
#define KEY_REPEAT_DELAY_MS 400
#define KEY_REPEAT_RATE_MS  40
static int repeat_key = 0;
static int repeat_next_ms;

static void PostKey(evtype_t type, int key, int typed)
{
    event_t ev;

    if (key <= 0 || key >= NUM_DOOM_KEYS)
    {
        return;
    }

    ev.type = type;
    ev.data1 = key;
    ev.data2 = type == ev_keydown ? key : 0;
    ev.data3 = type == ev_keydown ? typed : 0;
    ev.data4 = ev.data5 = ev.data6 = 0;
    D_PostEvent(&ev);
}

static int TypedChar(int key)
{
    // We only return typed characters when entering text, after
    // I_StartTextInput() has been called.
    if (!text_input_enabled)
    {
        return 0;
    }

    // If shift is held down, apply the original uppercase translation
    // table used under DOS (US keyboard layout, like vanilla Doom).
    if (keydown[KEY_RSHIFT] && key >= 0 && key < (int) arrlen(shiftxform))
    {
        return shiftxform[key];
    }

    return key;
}

static boolean PadHoldsKey(int key);

static void PollKeyboard(void)
{
    boolean now[NUM_DOOM_KEYS];
    int now_ms = I_GetTimeMS();
    size_t i;
    int key;

    memset(now, 0, sizeof(now));

    for (i = 0; i < arrlen(keymap); ++i)
    {
        if (input_state_cb(0, RETRO_DEVICE_KEYBOARD, 0, keymap[i].retrok))
        {
            now[keymap[i].key] = true;
        }
    }

    // Modifiers first, so that the shift state is known for typed chars.
    for (key = 1; key < NUM_DOOM_KEYS; ++key)
    {
        if (now[key] == keydown[key])
        {
            continue;
        }

        keydown[key] = now[key];

        if (now[key])
        {
            if (!PadHoldsKey(key))
            {
                PostKey(ev_keydown, key, TypedChar(key));
            }
            repeat_key = key;
            repeat_next_ms = now_ms + KEY_REPEAT_DELAY_MS;
        }
        else
        {
            if (!PadHoldsKey(key))
            {
                PostKey(ev_keyup, key, 0);
            }

            if (repeat_key == key)
            {
                repeat_key = 0;
            }
        }
    }

    // Repeat the last pressed key while held, but only in the menus: in
    // the game, held keys are tracked by state and a repeated keydown
    // would retrigger toggles such as "always run".
    if (repeat_key != 0 && keydown[repeat_key] && menuactive
     && repeat_key != KEY_RSHIFT && repeat_key != KEY_RCTRL
     && repeat_key != KEY_LALT && repeat_key != KEY_RALT)
    {
        if (now_ms - repeat_next_ms >= 0)
        {
            PostKey(ev_keydown, repeat_key, TypedChar(repeat_key));
            repeat_next_ms = now_ms + KEY_REPEAT_RATE_MS;
        }
    }
}

static void ReleaseKeyboard(void)
{
    int key;

    for (key = 1; key < NUM_DOOM_KEYS; ++key)
    {
        if (keydown[key])
        {
            keydown[key] = false;

            if (!PadHoldsKey(key))
            {
                PostKey(ev_keyup, key, 0);
            }
        }
    }

    repeat_key = 0;
}

void I_StartTextInput(int x1, int y1, int x2, int y2)
{
    (void) x1; (void) y1; (void) x2; (void) y2;
    text_input_enabled = true;
}

void I_StopTextInput(void)
{
    text_input_enabled = false;
}

// ---------------------------------------------------------------------
// Mouse
// ---------------------------------------------------------------------

// Bit mask of mouse button state. Doom numbering: Left=0, Right=1,
// Middle=2, WheelUp=3, WheelDown=4, XButton1=5, XButton2=6.
static unsigned int mouse_button_state = 0;

// Mouse motion reported by the frontend and not yet given to the game.
static int pending_mouse_x, pending_mouse_y;

static void PostMouseButtons(void)
{
    event_t ev;

    ev.type = ev_mouse;
    ev.data1 = mouse_button_state;
    ev.data2 = ev.data3 = 0;
    ev.data4 = ev.data5 = ev.data6 = 0;
    D_PostEvent(&ev);
}

static void PollMouse(void)
{
    static const struct
    {
        unsigned id;
        int button;
    } buttons[] =
    {
        { RETRO_DEVICE_ID_MOUSE_LEFT,     0 },
        { RETRO_DEVICE_ID_MOUSE_RIGHT,    1 },
        { RETRO_DEVICE_ID_MOUSE_MIDDLE,   2 },
        { RETRO_DEVICE_ID_MOUSE_BUTTON_4, 5 },
        { RETRO_DEVICE_ID_MOUSE_BUTTON_5, 6 },
    };
    unsigned int state = mouse_button_state & ~((1u << 3) | (1u << 4));
    size_t i;

    pending_mouse_x += input_state_cb(0, RETRO_DEVICE_MOUSE, 0,
                                      RETRO_DEVICE_ID_MOUSE_X);
    pending_mouse_y += input_state_cb(0, RETRO_DEVICE_MOUSE, 0,
                                      RETRO_DEVICE_ID_MOUSE_Y);

    for (i = 0; i < arrlen(buttons); ++i)
    {
        if (input_state_cb(0, RETRO_DEVICE_MOUSE, 0, buttons[i].id))
        {
            state |= 1u << buttons[i].button;
        }
        else
        {
            state &= ~(1u << buttons[i].button);
        }
    }

    if (state != mouse_button_state)
    {
        mouse_button_state = state;
        PostMouseButtons();
    }

    // The wheel is treated as two buttons that are pressed and released
    // at once, like the SDL build does.
    if (input_state_cb(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_WHEELUP))
    {
        mouse_button_state |= 1u << 3;
        PostMouseButtons();
        mouse_button_state &= ~(1u << 3);
        PostMouseButtons();
    }

    if (input_state_cb(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_WHEELDOWN))
    {
        mouse_button_state |= 1u << 4;
        PostMouseButtons();
        mouse_button_state &= ~(1u << 4);
        PostMouseButtons();
    }
}

static void ReleaseMouse(void)
{
    pending_mouse_x = pending_mouse_y = 0;

    if (mouse_button_state != 0)
    {
        mouse_button_state = 0;
        PostMouseButtons();
    }
}

// [crispy] Adjustable mouse accel threshold when running uncapped.
static float x_threshold;
static float y_threshold;

// [crispy] Track the last gametic's worth of mouse movement in ring buffers.
// Each element is a bin for the mouse movement recorded in that millisecond.
// The running total is used to determine if mouse acceleration should be
// applied.

#define MOUSE_BUFFER_SIZE 32
#define MOUSE_BUFFER_DEPTH_MS 28

typedef struct
{
    int values[MOUSE_BUFFER_SIZE];
    int head;
    int tail;
    int size;
    int total;
} mousebuffer_t;

static mousebuffer_t mousex;
static mousebuffer_t mousey;

static void ResetMouseBuffer(mousebuffer_t *buf)
{
    buf->head = buf->tail = buf->size = buf->total = 0;
}

static void UpdateMouseBuffer(mousebuffer_t *buf, int value, int delta_ms)
{
    int i;

    for (i = 0; i < delta_ms; i++)
    {
        if (buf->size == MOUSE_BUFFER_DEPTH_MS)
        {
            buf->tail = (buf->tail + 1) & (MOUSE_BUFFER_SIZE - 1);
            buf->total -= buf->values[buf->tail];
        }
        else
        {
            buf->size++;
        }
        buf->head = (buf->head + 1) & (MOUSE_BUFFER_SIZE - 1);
        buf->values[buf->head] = 0;
    }

    buf->total += value;
    buf->values[buf->head] += value;
}

static void UpdateMouseAccel(int x, int y)
{
    static uint64_t last_read;
    const uint64_t current_read = I_GetTimeMS();
    uint64_t delta_t;

    delta_t = current_read - last_read;
    last_read = current_read;

    if (!crispy->uncapped)
    {
        x_threshold = mouse_threshold;
        y_threshold = mouse_threshold_y;
        mousex.total = x;
        mousey.total = y;
    }
    else if (delta_t > MOUSE_BUFFER_DEPTH_MS)
    {
        ResetMouseBuffer(&mousex);
        ResetMouseBuffer(&mousey);
        UpdateMouseBuffer(&mousex, x, 1);
        UpdateMouseBuffer(&mousey, y, 1);
        x_threshold = mouse_threshold;
        y_threshold = mouse_threshold_y;
    }
    else
    {
        UpdateMouseBuffer(&mousex, x, (int) delta_t);
        UpdateMouseBuffer(&mousey, y, (int) delta_t);
        x_threshold = mouse_threshold * delta_t * TICRATE / 1000.0;
        y_threshold = mouse_threshold_y * delta_t * TICRATE / 1000.0;
    }
}

// [crispy] Change to double
double I_AccelerateMouse(int val)
{
    if (val < 0)
        return -I_AccelerateMouse(-val);

    if (abs(mousex.total) > mouse_threshold)
    {
        return (val - x_threshold) * mouse_acceleration + x_threshold;
    }
    else
    {
        return val;
    }
}

// [crispy] Change to double
double I_AccelerateMouseY(int val)
{
    if (val < 0)
        return -I_AccelerateMouseY(-val);

    if (abs(mousey.total) > mouse_threshold_y)
    {
        return (val - y_threshold) * mouse_acceleration_y + y_threshold;
    }
    else
    {
        return val;
    }
}

// Read the change in mouse state to generate mouse motion events.
// This combines all mouse movement for a tic into one mouse motion event.
void I_ReadMouse(void)
{
    int x = pending_mouse_x;
    int y = pending_mouse_y;
    event_t ev;

    pending_mouse_x = pending_mouse_y = 0;

    UpdateMouseAccel(x, y); // [crispy]

    if (x != 0 || y != 0)
    {
        ev.type = ev_mouse;
        ev.data1 = mouse_button_state;
        ev.data2 = x;
        ev.data3 = -y; // [crispy] novert is handled in src/doom/g_game.c
        ev.data4 = ev.data5 = ev.data6 = 0;
        D_PostEvent(&ev);
    }
}

// [crispy] per-frame mouse look when running uncapped
void I_ReadMouseUncapped(void)
{
    int x = pending_mouse_x;
    int y = pending_mouse_y;

    pending_mouse_x = pending_mouse_y = 0;

    UpdateMouseAccel(x, y);

    if (x != 0 || y != 0)
    {
        fastmouse.data2 = x;
        fastmouse.data3 = -y; // [crispy]
        newfastmouse = true;
    }
}

// ---------------------------------------------------------------------
// Gamepad
// ---------------------------------------------------------------------

// Virtual joystick buttons, i.e. bit numbers of ev_joystick's data1.
// The joyb_* configuration variables are pointed at these.
enum
{
    VB_FIRE       = 0,
    VB_STRAFE     = 1,
    VB_SPEED      = 2,  // only used by joyb_speed's "always run" handling
    VB_USE        = 3,
    VB_PREVWEAPON = 4,
    VB_NEXTWEAPON = 5,
    VB_MENU       = 6,
    VB_AUTOMAP    = 7,
    VB_JUMP       = 8,
    VB_STRAFELEFT = 9,
    VB_STRAFERIGHT = 10,
};

#define PAD_BIT(id) (1u << (id))

typedef struct
{
    uint32_t buttons;  // RetroPad buttons, PAD_BIT(RETRO_DEVICE_ID_JOYPAD_*)
    int lx, ly, rx, ry;
} padstate_t;

static padstate_t pad;
static uint32_t pad_prev_buttons;

// Buttons held when the game started after setup: ignored until released.
static uint32_t pad_ignored_buttons;

// Presses of "one-shot" buttons are latched until the game has seen
// them, since the joystick is only polled when joywait has expired.
static unsigned int latched_vbuttons;

// Game actions that are delivered as key presses (they have no joyb_*
// binding in Crispy Doom), and the key currently held for each.
typedef struct
{
    unsigned pad_id;
    int *key_binding;
    int held_key;
} padkey_t;

// The extra buttons (L2, R2, L3, R3): their actions that are key presses
// (SetPadKeyBindings), in the order of lr_input_options.extra[].
static padkey_t padkeys[LR_NUM_EXTRA_BUTTONS] =
{
    { RETRO_DEVICE_ID_JOYPAD_L2, &key_speed,         0 }, // Run
    { RETRO_DEVICE_ID_JOYPAD_R2, NULL,               0 },
    { RETRO_DEVICE_ID_JOYPAD_L3, &key_toggleautorun, 0 }, // Toggle Always Run
    { RETRO_DEVICE_ID_JOYPAD_R3, NULL,               0 },
};

// The key an optional action presses (NULL: none, or not a key).
static int *PadActionKey(lr_padaction_t action)
{
    switch (action)
    {
        case LR_PADACT_RUN:               return &key_speed;
        case LR_PADACT_TOGGLE_ALWAYS_RUN: return &key_toggleautorun;
        case LR_PADACT_CENTER_VIEW:       return &key_lookcenter;
        case LR_PADACT_QUICK_SAVE:        return &key_menu_qsave;
        case LR_PADACT_QUICK_LOAD:        return &key_menu_qload;
        default:                          return NULL;
    }
}

static void ReadPad(unsigned port, padstate_t *state)
{
    unsigned id;

    state->buttons = 0;

    if (have_bitmasks)
    {
        state->buttons = (uint32_t) input_state_cb(port, RETRO_DEVICE_JOYPAD, 0,
                                                   RETRO_DEVICE_ID_JOYPAD_MASK);
    }
    else
    {
        for (id = 0; id <= RETRO_DEVICE_ID_JOYPAD_R3; ++id)
        {
            if (input_state_cb(port, RETRO_DEVICE_JOYPAD, 0, id))
            {
                state->buttons |= PAD_BIT(id);
            }
        }
    }

    state->lx = input_state_cb(port, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT,
                               RETRO_DEVICE_ID_ANALOG_X);
    state->ly = input_state_cb(port, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT,
                               RETRO_DEVICE_ID_ANALOG_Y);
    state->rx = input_state_cb(port, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT,
                               RETRO_DEVICE_ID_ANALOG_X);
    state->ry = input_state_cb(port, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT,
                               RETRO_DEVICE_ID_ANALOG_Y);
}

static void PollGamepad(void)
{
    ReadPad(0, &pad);

    pad_ignored_buttons &= pad.buttons;
    pad.buttons &= ~pad_ignored_buttons;
}

static boolean PadPressed(unsigned id)
{
    return (pad.buttons & PAD_BIT(id)) != 0;
}

static boolean PadJustPressed(unsigned id)
{
    return (pad.buttons & PAD_BIT(id)) != 0
        && (pad_prev_buttons & PAD_BIT(id)) == 0;
}

static boolean PadHoldsKey(int key)
{
    size_t i;

    for (i = 0; i < arrlen(padkeys); ++i)
    {
        if (padkeys[i].held_key == key)
        {
            return true;
        }
    }

    return false;
}

// Actions delivered as key events: press and release the bound key,
// unless the keyboard (or another button) holds it too.
static void UpdatePadKeys(boolean active)
{
    size_t i;

    for (i = 0; i < arrlen(padkeys); ++i)
    {
        padkey_t *pk = &padkeys[i];
        boolean pressed = active && pk->key_binding != NULL
                       && PadPressed(pk->pad_id);

        if (pressed && pk->held_key == 0)
        {
            int key = *pk->key_binding;

            if (key > 0 && key < NUM_DOOM_KEYS)
            {
                boolean held = keydown[key] || PadHoldsKey(key);

                pk->held_key = key;

                if (!held)
                {
                    PostKey(ev_keydown, key, 0);
                }
            }
        }
        else if (!pressed && pk->held_key != 0)
        {
            int key = pk->held_key;

            pk->held_key = 0;

            if (!keydown[key] && !PadHoldsKey(key))
            {
                PostKey(ev_keyup, key, 0);
            }
        }
    }
}

// Points the extra buttons at the keys of their actions (core options),
// letting go of a key that a button holds for its former action.
static void SetPadKeyBindings(void)
{
    size_t i;

    for (i = 0; i < arrlen(padkeys); ++i)
    {
        padkey_t *pk = &padkeys[i];
        int *binding = PadActionKey(lr_input_options.extra[i]);

        if (binding != pk->key_binding && pk->held_key != 0)
        {
            int key = pk->held_key;

            pk->held_key = 0;

            if (!keydown[key] && !PadHoldsKey(key))
            {
                PostKey(ev_keyup, key, 0);
            }
        }

        pk->key_binding = binding;
    }
}

// A key pressed and let go at once (quick save and quick load from the
// gamepads of players 2 to 4), unless the keyboard or a button holds it.
static void TapKey(int key)
{
    if (key <= 0 || key >= NUM_DOOM_KEYS || keydown[key] || PadHoldsKey(key))
    {
        return;
    }

    PostKey(ev_keydown, key, 0);
    PostKey(ev_keyup, key, 0);
}

static void LatchPadButtons(void)
{
    if (menuactive)
    {
        // Menu: B confirms, A goes back, like in the frontend's own menu.
        // Crispy Doom treats the fire and use buttons as confirm and back.
        if (PadJustPressed(RETRO_DEVICE_ID_JOYPAD_B))
            latched_vbuttons |= 1u << VB_FIRE;
        if (PadJustPressed(RETRO_DEVICE_ID_JOYPAD_A))
            latched_vbuttons |= 1u << VB_USE;
    }
    else
    {
        if (PadJustPressed(RETRO_DEVICE_ID_JOYPAD_SELECT))
            latched_vbuttons |= 1u << VB_AUTOMAP;
    }

    if (PadJustPressed(RETRO_DEVICE_ID_JOYPAD_START))
        latched_vbuttons |= 1u << VB_MENU;
}

// Convert a stick axis to Crispy Doom's fixed point range [-1, 1],
// rescaling what is left outside the dead zone.
static int AxisToFixed(int value)
{
    const int max = 32767;
    int deadzone = max * lr_input_options.deadzone / 100;
    int magnitude = abs(value);
    fixed_t result;

    if (magnitude <= deadzone)
    {
        return 0;
    }

    if (magnitude > max)
    {
        magnitude = max;
    }

    result = (fixed_t) ((int64_t) (magnitude - deadzone) * FRACUNIT
                        / (max - deadzone));

    return value < 0 ? -result : result;
}

#define DIRECTION_DEADZONE (50 * 32768 / 100)

static int StickDirections(int x, int y)
{
    int dir = JOY_DIR_NONE;

    if (y < -DIRECTION_DEADZONE) dir |= JOY_DIR_UP;
    if (y > DIRECTION_DEADZONE)  dir |= JOY_DIR_DOWN;
    if (x < -DIRECTION_DEADZONE) dir |= JOY_DIR_LEFT;
    if (x > DIRECTION_DEADZONE)  dir |= JOY_DIR_RIGHT;

    return dir;
}

static void PostGamepadEvent(void)
{
    event_t ev;
    unsigned int vbuttons = latched_vbuttons;
    int dpad = JOY_DIR_NONE;
    int dpad_x = 0, dpad_y = 0;

    latched_vbuttons = 0;

    if (PadPressed(RETRO_DEVICE_ID_JOYPAD_UP))    { dpad |= JOY_DIR_UP;    dpad_y -= FRACUNIT; }
    if (PadPressed(RETRO_DEVICE_ID_JOYPAD_DOWN))  { dpad |= JOY_DIR_DOWN;  dpad_y += FRACUNIT; }
    if (PadPressed(RETRO_DEVICE_ID_JOYPAD_LEFT))  { dpad |= JOY_DIR_LEFT;  dpad_x -= FRACUNIT; }
    if (PadPressed(RETRO_DEVICE_ID_JOYPAD_RIGHT)) { dpad |= JOY_DIR_RIGHT; dpad_x += FRACUNIT; }

    ev.type = ev_joystick;
    ev.data6 = (dpad << DPAD_SHIFT)
             | (StickDirections(pad.lx, pad.ly) << LSTICK_SHIFT)
             | (StickDirections(pad.rx, pad.ry) << RSTICK_SHIFT);

    if (menuactive)
    {
        // Only navigation and the latched confirm/back/menu presses.
        ev.data2 = ev.data3 = ev.data4 = ev.data5 = 0;
    }
    else
    {
        int i;

        // A layout for SNES-style controllers: B fires, Y is Use / Strafe
        // On (it uses when pressed, and strafes while held), X and A
        // cycle the weapons, L and R strafe.
        if (PadPressed(RETRO_DEVICE_ID_JOYPAD_B))  vbuttons |= 1u << VB_FIRE;
        if (PadPressed(RETRO_DEVICE_ID_JOYPAD_Y))
            vbuttons |= (1u << VB_USE) | (1u << VB_STRAFE);
        if (PadPressed(RETRO_DEVICE_ID_JOYPAD_X))  vbuttons |= 1u << VB_PREVWEAPON;
        if (PadPressed(RETRO_DEVICE_ID_JOYPAD_A))  vbuttons |= 1u << VB_NEXTWEAPON;
        if (PadPressed(RETRO_DEVICE_ID_JOYPAD_L))  vbuttons |= 1u << VB_STRAFELEFT;
        if (PadPressed(RETRO_DEVICE_ID_JOYPAD_R))  vbuttons |= 1u << VB_STRAFERIGHT;

        // The extra buttons' optional actions that are no key presses.
        for (i = 0; i < LR_NUM_EXTRA_BUTTONS; i++)
        {
            if (lr_input_options.extra[i] == LR_PADACT_JUMP
             && PadPressed(padkeys[i].pad_id))
            {
                vbuttons |= 1u << VB_JUMP;
            }
        }

        // Turning (right stick X, D-pad left/right), moving (left stick Y,
        // D-pad up/down), strafing (left stick X), looking (right stick Y).
        ev.data2 = BETWEEN(-FRACUNIT, FRACUNIT, AxisToFixed(pad.rx) + dpad_x);
        ev.data3 = BETWEEN(-FRACUNIT, FRACUNIT, AxisToFixed(pad.ly) + dpad_y);
        ev.data4 = AxisToFixed(pad.lx);
        ev.data5 = AxisToFixed(pad.ry);

        if (lr_input_options.invert_look)
        {
            ev.data5 = -ev.data5;
        }
    }

    ev.data1 = (int) vbuttons;
    D_PostEvent(&ev);
}

// ---------------------------------------------------------------------
// The gamepads of players 2 to 4 (ports 2 to 4), in a local multiplayer
// game
// ---------------------------------------------------------------------

typedef struct
{
    boolean enabled;            // the port's device type is not None
    padstate_t pad;
    uint32_t prev_buttons;

    // Menu presses (VB_FIRE confirm, VB_USE back, VB_MENU), latched until
    // the menu has seen them, as player 1's.
    unsigned int latched_vbuttons;
} localport_t;

static localport_t localports[MAXLOCALPLAYERS] = {
    { false }, { true }, { true }, { true },
};

static void ClearLocalPad(int player)
{
    memset(&localpads[player], 0, sizeof(localpads[player]));
}

static void ResetLocalPort(int player)
{
    localport_t *const lport = &localports[player];

    memset(&lport->pad, 0, sizeof(lport->pad));
    lport->prev_buttons = 0;
    lport->latched_vbuttons = 0;
    ClearLocalPad(player);
}

// Fills in localpads[player] for G_BuildLocalTiccmd, or latches the
// presses that work the menu.
static void UpdateLocalPad(int player)
{
    localport_t *const lport = &localports[player];
    localpad_t *const lp = &localpads[player];
    const padstate_t *const lpad = &lport->pad;
    const uint32_t buttons = lpad->buttons;
    const uint32_t pressed = buttons & ~lport->prev_buttons;
    unsigned int held = 0;
    fixed_t dpad_x = 0, dpad_y = 0;
    int i;

#define HELD(id)    ((buttons & PAD_BIT(RETRO_DEVICE_ID_JOYPAD_ ## id)) != 0)
#define PRESSED(id) ((pressed & PAD_BIT(RETRO_DEVICE_ID_JOYPAD_ ## id)) != 0)

    if (PRESSED(START))
    {
        lport->latched_vbuttons |= 1u << VB_MENU;
    }

    if (menuactive)
    {
        // B confirms, A goes back.
        if (PRESSED(B)) lport->latched_vbuttons |= 1u << VB_FIRE;
        if (PRESSED(A)) lport->latched_vbuttons |= 1u << VB_USE;

        ClearLocalPad(player);
        return;
    }

    // The same buttons as player 1's gamepad.
    if (HELD(B))   held |= LP_FIRE;
    if (HELD(Y))   held |= LP_USE | LP_STRAFE;  // Use / Strafe On
    if (HELD(L))   held |= LP_STRAFELEFT;
    if (HELD(R))   held |= LP_STRAFERIGHT;

    if (PRESSED(X))      lp->pressed |= LP_PREVWEAPON;
    if (PRESSED(A))      lp->pressed |= LP_NEXTWEAPON;
    if (PRESSED(SELECT)) lp->pressed |= LP_AUTOMAP;

    // The extra buttons' optional actions.
    for (i = 0; i < LR_NUM_EXTRA_BUTTONS; i++)
    {
        const uint32_t bit = PAD_BIT(padkeys[i].pad_id);
        const lr_padaction_t action = lr_input_options.extra[i];

        switch (action)
        {
            case LR_PADACT_RUN:
                if (buttons & bit) held |= LP_RUN;
                break;
            case LR_PADACT_TOGGLE_ALWAYS_RUN:
                if (pressed & bit) lp->pressed |= LP_AUTORUN;
                break;
            case LR_PADACT_JUMP:
                if (buttons & bit) held |= LP_JUMP;
                break;
            case LR_PADACT_CENTER_VIEW:
                if (buttons & bit) held |= LP_CENTERVIEW;
                if (pressed & bit) lp->pressed |= LP_CENTERVIEW;
                break;
            case LR_PADACT_QUICK_SAVE:
            case LR_PADACT_QUICK_LOAD:
                if (pressed & bit) TapKey(*PadActionKey(action));
                break;
            default:
                break;
        }
    }

    if (HELD(UP))    dpad_y -= FRACUNIT;
    if (HELD(DOWN))  dpad_y += FRACUNIT;
    if (HELD(LEFT))  dpad_x -= FRACUNIT;
    if (HELD(RIGHT)) dpad_x += FRACUNIT;

#undef HELD
#undef PRESSED

    lp->held = held;
    lp->turn = BETWEEN(-FRACUNIT, FRACUNIT, AxisToFixed(lpad->rx) + dpad_x);
    lp->move = BETWEEN(-FRACUNIT, FRACUNIT, AxisToFixed(lpad->ly) + dpad_y);
    lp->strafe = AxisToFixed(lpad->lx);
    lp->look = AxisToFixed(lpad->ry);

    if (lr_input_options.invert_look)
    {
        lp->look = -lp->look;
    }
}

static void PollLocalPads(void)
{
    int player;

    for (player = 1; player < MAXLOCALPLAYERS; player++)
    {
        localport_t *const lport = &localports[player];

        if (!lport->enabled || player >= localplayers)
        {
            ResetLocalPort(player);
            continue;
        }

        ReadPad(player, &lport->pad);
        UpdateLocalPad(player);
        lport->prev_buttons = lport->pad.buttons;
    }
}

// Players 2 to 4 in the menu (M_LocalPadResponder): opening it, and while
// it is open, moving through it, confirming and going back.
static void PostLocalPadEvent(int player)
{
    localport_t *const lport = &localports[player];
    const padstate_t *const lpad = &lport->pad;
    event_t ev;
    int dpad = JOY_DIR_NONE;

    if (!menuactive && !(lport->latched_vbuttons & (1u << VB_MENU)))
    {
        lport->latched_vbuttons = 0;
        return;
    }

    if (lpad->buttons & PAD_BIT(RETRO_DEVICE_ID_JOYPAD_UP))    dpad |= JOY_DIR_UP;
    if (lpad->buttons & PAD_BIT(RETRO_DEVICE_ID_JOYPAD_DOWN))  dpad |= JOY_DIR_DOWN;
    if (lpad->buttons & PAD_BIT(RETRO_DEVICE_ID_JOYPAD_LEFT))  dpad |= JOY_DIR_LEFT;
    if (lpad->buttons & PAD_BIT(RETRO_DEVICE_ID_JOYPAD_RIGHT)) dpad |= JOY_DIR_RIGHT;

    memset(&ev, 0, sizeof(ev));
    ev.type = ev_localpad;
    ev.data1 = (int) lport->latched_vbuttons;
    ev.data6 = (dpad << DPAD_SHIFT)
             | (StickDirections(lpad->lx, lpad->ly) << LSTICK_SHIFT)
             | (StickDirections(lpad->rx, lpad->ry) << RSTICK_SHIFT);

    lport->latched_vbuttons = 0;

    // Nothing to tell the menu.
    if (ev.data1 == 0 && ev.data6 == 0)
    {
        return;
    }

    D_PostEvent(&ev);
}

static void ReleaseGamepad(void)
{
    event_t ev;
    int i;

    memset(&pad, 0, sizeof(pad));
    pad_prev_buttons = 0;
    latched_vbuttons = 0;
    UpdatePadKeys(false);

    for (i = 1; i < MAXLOCALPLAYERS; i++)
    {
        ResetLocalPort(i);
    }

    memset(&ev, 0, sizeof(ev));
    ev.type = ev_joystick;
    D_PostEvent(&ev);
}

// Point the joyb_* bindings at the core's fixed virtual buttons.
static void SetJoystickBindings(void)
{
    joybfire = VB_FIRE;
    joybstrafe = VB_STRAFE;
    joybuse = VB_USE;
    joybprevweapon = VB_PREVWEAPON;
    joybnextweapon = VB_NEXTWEAPON;
    joybmenu = VB_MENU;
    joybautomap = VB_AUTOMAP;
    joybjump = VB_JUMP;
    joybstrafeleft = VB_STRAFELEFT;
    joybstraferight = VB_STRAFERIGHT;

    // joyb_speed doubles as the "always run" switch; keep that state.
    if (joybspeed < DOOM_MAX_JOY_BUTTONS)
    {
        joybspeed = VB_SPEED;
    }

    use_analog = 1;
}

// ---------------------------------------------------------------------
// Interface from i_video.h / i_joystick.h / i_input.h
// ---------------------------------------------------------------------

// Called before processing each tic.
void I_StartTic(void)
{
    if (kbm_enabled && usemouse)
    {
        I_ReadMouse();
    }

    if (joywait < (unsigned int) I_GetTime())
    {
        if (pad_enabled)
        {
            PostGamepadEvent();
        }

        if (LOCALGAME)
        {
            int i;

            for (i = 1; i < localplayers && i < MAXLOCALPLAYERS; i++)
            {
                if (localports[i].enabled)
                {
                    PostLocalPadEvent(i);
                }
            }
        }
    }
}

// [crispy] Called once per rendered frame when running uncapped.
void I_StartDisplay(void)
{
    if (kbm_enabled && usemouse)
    {
        I_ReadMouseUncapped();
    }
}

void I_InitJoystick(void)
{
    SetJoystickBindings();
}

void I_ShutdownJoystick(void)
{
}

void I_UpdateJoystick(void)
{
}

void I_BindInputVariables(void)
{
    M_BindFloatVariable("mouse_acceleration",      &mouse_acceleration);
    M_BindIntVariable("mouse_threshold",           &mouse_threshold);
    M_BindIntVariable("vanilla_keyboard_mapping",  &vanilla_keyboard_mapping);
    M_BindIntVariable("novert",                    &novert);
    M_BindFloatVariable("mouse_acceleration_y",    &mouse_acceleration_y); // [crispy]
    M_BindIntVariable("mouse_threshold_y",         &mouse_threshold_y); // [crispy]
    M_BindIntVariable("mouse_y_invert",            &mouse_y_invert); // [crispy]
}

void I_BindStrifeInputVariables(void)
{
}

void I_BindJoystickVariables(void)
{
    int i;

    M_BindIntVariable("use_joystick",          &usejoystick);
    M_BindIntVariable("use_gamepad",           &use_gamepad);
    M_BindIntVariable("gamepad_type",          &gamepad_type);
    M_BindStringVariable("joystick_guid",      &joystick_guid);
    M_BindIntVariable("joystick_index",        &joystick_index);
    M_BindIntVariable("joystick_x_axis",       &joystick_x_axis);
    M_BindIntVariable("joystick_y_axis",       &joystick_y_axis);
    M_BindIntVariable("joystick_strafe_axis",  &joystick_strafe_axis);
    M_BindIntVariable("joystick_x_invert",     &joystick_x_invert);
    M_BindIntVariable("joystick_y_invert",     &joystick_y_invert);
    M_BindIntVariable("joystick_strafe_invert",&joystick_strafe_invert);
    M_BindIntVariable("joystick_look_axis",    &joystick_look_axis);
    M_BindIntVariable("joystick_look_invert",  &joystick_look_invert);
    M_BindIntVariable("joystick_x_dead_zone", &joystick_x_dead_zone);
    M_BindIntVariable("joystick_y_dead_zone", &joystick_y_dead_zone);
    M_BindIntVariable("joystick_strafe_dead_zone", &joystick_strafe_dead_zone);
    M_BindIntVariable("joystick_look_dead_zone", &joystick_look_dead_zone);
    M_BindIntVariable("use_analog", &use_analog);
    M_BindIntVariable("joystick_turn_sensitivity", &joystick_turn_sensitivity);
    M_BindIntVariable("joystick_move_sensitivity", &joystick_move_sensitivity);
    M_BindIntVariable("joystick_look_sensitivity", &joystick_look_sensitivity);

    for (i = 0; i < NUM_VIRTUAL_BUTTONS; ++i)
    {
        char name[32];
        M_snprintf(name, sizeof(name), "joystick_physical_button%i", i);
        M_BindIntVariable(name, &joystick_physical_buttons[i]);
    }
}

// ---------------------------------------------------------------------
// Interface used by libretro.c
// ---------------------------------------------------------------------

void LR_InputSetCallbacks(retro_input_poll_t poll, retro_input_state_t state)
{
    input_poll_cb = poll;
    input_state_cb = state;
}

static void ReleaseAll(void)
{
    ReleaseKeyboard();
    ReleaseMouse();
    ReleaseGamepad();
}

// Port 1's device type: Gamepad, or None to leave the gamepad out. The
// keyboard and the mouse do not depend on it (LR_InputApplyOptions). Ports
// 2 to 4: the gamepads of players 2 to 4 of a local multiplayer game.
void LR_InputSetDevice(unsigned port, unsigned device)
{
    boolean enabled = device != RETRO_DEVICE_NONE;

    if (port >= 1 && port < MAXLOCALPLAYERS)
    {
        localport_t *const lport = &localports[port];

        if (enabled != lport->enabled)
        {
            LR_Log(RETRO_LOG_INFO, "Player %u gamepad: %s\n", port + 1,
                   enabled ? "on" : "off (device type None)");

            if (!enabled)
            {
                ResetLocalPort(port);
            }

            lport->enabled = enabled;
        }

        return;
    }

    if (port != 0)
    {
        return;
    }

    if (enabled != pad_enabled)
    {
        LR_Log(RETRO_LOG_INFO, "Player 1 gamepad: %s\n",
               enabled ? "on" : "off (device type None)");

        if (!enabled)
        {
            ReleaseGamepad();
        }

        pad_enabled = enabled;
    }
}

// The names of the optional actions in Quick Menu > Controls.
static const char *PadActionName(lr_padaction_t action)
{
    switch (action)
    {
        case LR_PADACT_RUN:               return "Run";
        case LR_PADACT_TOGGLE_ALWAYS_RUN: return "Toggle Always Run";
        case LR_PADACT_JUMP:              return "Jump";
        case LR_PADACT_CENTER_VIEW:       return "Center View";
        case LR_PADACT_QUICK_SAVE:        return "Quick Save";
        case LR_PADACT_QUICK_LOAD:        return "Quick Load";
        default:                          return NULL;
    }
}

// The extra buttons' actions that the Controls menu names.
static lr_padaction_t described_extra[LR_NUM_EXTRA_BUTTONS];

// The names of the buttons in Quick Menu > Controls, the same for all 16
// ports: the extra buttons (L2, R2, L3, R3) are named after the actions
// their core options give them, and left out while unmapped.
static void SetInputDescriptors(void)
{
    enum { FIXED_DESCRIPTORS = 16 };
    static const struct
    {
        unsigned device, index, id;
        const char *description;
    } fixed[FIXED_DESCRIPTORS] =
    {
#define DESC(id, text) \
    { RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_ ## id, text }
#define ADESC(index, axis, text) \
    { RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_ ## index, \
      RETRO_DEVICE_ID_ANALOG_ ## axis, text }
        DESC(UP,     "Move Forward"),
        DESC(DOWN,   "Move Backward"),
        DESC(LEFT,   "Turn Left"),
        DESC(RIGHT,  "Turn Right"),
        DESC(B,      "Fire"),
        DESC(Y,      "Use / Strafe On"),
        DESC(X,      "Previous Weapon"),
        DESC(A,      "Next Weapon"),
        DESC(L,      "Strafe Left"),
        DESC(R,      "Strafe Right"),
        DESC(SELECT, "Automap"),
        DESC(START,  "Menu"),
        ADESC(LEFT,  X, "Strafe Left / Right"),
        ADESC(LEFT,  Y, "Move Forward / Backward"),
        ADESC(RIGHT, X, "Turn Left / Right"),
        ADESC(RIGHT, Y, "Look Up / Down"),
#undef DESC
#undef ADESC
    };
    static struct retro_input_descriptor
        descriptors[LR_MAX_PORTS * (FIXED_DESCRIPTORS + LR_NUM_EXTRA_BUTTONS) + 1];
    size_t n = 0;
    unsigned port;
    int i;

    for (port = 0; port < LR_MAX_PORTS; port++)
    {
        for (i = 0; i < FIXED_DESCRIPTORS; i++)
        {
            struct retro_input_descriptor *d = &descriptors[n++];

            d->port = port;
            d->device = fixed[i].device;
            d->index = fixed[i].index;
            d->id = fixed[i].id;
            d->description = fixed[i].description;
        }

        for (i = 0; i < LR_NUM_EXTRA_BUTTONS; i++)
        {
            const char *name = PadActionName(lr_input_options.extra[i]);
            struct retro_input_descriptor *d;

            if (name == NULL)
            {
                continue;
            }

            d = &descriptors[n++];
            d->port = port;
            d->device = RETRO_DEVICE_JOYPAD;
            d->index = 0;
            d->id = padkeys[i].pad_id;
            d->description = name;
        }
    }

    memset(&descriptors[n], 0, sizeof(descriptors[n]));
    memcpy(described_extra, lr_input_options.extra, sizeof(described_extra));

    if (lr_environ_cb != NULL)
    {
        lr_environ_cb(RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS, descriptors);
    }
}

void LR_InputRegisterControls(void)
{
    // The keyboard and the mouse are no device type: player one always
    // has them, next to the gamepad. Ports 2 to 4 are players 2 to 4 of a
    // local multiplayer game (Setup: Level Warp, Local players); RetroArch
    // can bind the controls of all 16 ports.
    static const struct retro_controller_description gamepad_types[] =
    {
        { "Gamepad", LR_DEVICE_GAMEPAD },
    };

    static const struct retro_controller_info ports[LR_MAX_PORTS + 1] =
    {
        { gamepad_types, 1 }, { gamepad_types, 1 },
        { gamepad_types, 1 }, { gamepad_types, 1 },
        { gamepad_types, 1 }, { gamepad_types, 1 },
        { gamepad_types, 1 }, { gamepad_types, 1 },
        { gamepad_types, 1 }, { gamepad_types, 1 },
        { gamepad_types, 1 }, { gamepad_types, 1 },
        { gamepad_types, 1 }, { gamepad_types, 1 },
        { gamepad_types, 1 }, { gamepad_types, 1 },
        { NULL, 0 },
    };

    lr_environ_cb(RETRO_ENVIRONMENT_SET_CONTROLLER_INFO, (void *) ports);
    SetInputDescriptors();

    have_bitmasks = lr_environ_cb(RETRO_ENVIRONMENT_GET_INPUT_BITMASKS, NULL);
}

// Called once per retro_run(), before the game runs.
void LR_InputPoll(void)
{
    if (input_poll_cb == NULL || input_state_cb == NULL)
    {
        return;
    }

    input_poll_cb();

    if (pad_enabled)
    {
        PollGamepad();
        LatchPadButtons();
        UpdatePadKeys(!menuactive);
        pad_prev_buttons = pad.buttons;
    }

    PollLocalPads();

    if (kbm_enabled)
    {
        PollKeyboard();

        if (usemouse)
        {
            PollMouse();
        }
    }
}

// Forget all held input (used on reset / when the game restarts).
void LR_InputReset(void)
{
    ReleaseAll();
}

// ---------------------------------------------------------------------
// Setup (crispy-doom-setup's text screen, see lr_setup.c)
// ---------------------------------------------------------------------
//
// Setup reads the keyboard, the mouse and the gamepad whatever the device
// type of port 1: the keyboard and mouse to set up their controls, the
// gamepad to find one's way around.
//
// Gamepad: D-pad or left stick to move, B to select, A to go back,
// X to clear a control, L and R to scroll a page.

static const struct
{
    unsigned id;
    int key;
} setup_pad_keys[] =
{
    { RETRO_DEVICE_ID_JOYPAD_UP,    KEY_UPARROW },
    { RETRO_DEVICE_ID_JOYPAD_DOWN,  KEY_DOWNARROW },
    { RETRO_DEVICE_ID_JOYPAD_LEFT,  KEY_LEFTARROW },
    { RETRO_DEVICE_ID_JOYPAD_RIGHT, KEY_RIGHTARROW },
    { RETRO_DEVICE_ID_JOYPAD_B,     KEY_ENTER },
    { RETRO_DEVICE_ID_JOYPAD_START, KEY_ENTER },
    { RETRO_DEVICE_ID_JOYPAD_A,     KEY_ESCAPE },
    { RETRO_DEVICE_ID_JOYPAD_X,     KEY_BACKSPACE },
    { RETRO_DEVICE_ID_JOYPAD_L,     KEY_PGUP },
    { RETRO_DEVICE_ID_JOYPAD_R,     KEY_PGDN },
};

#define SETUP_STICK_THRESHOLD 0x4000

static boolean setup_keydown[NUM_DOOM_KEYS];
static int setup_repeat_key = 0;
static unsigned int setup_repeat_next_ms;

// Mouse position on the text screen image, in pixels.
static int setup_mouse_x = TXT_LR_SCREEN_WIDTH / 2;
static int setup_mouse_y = TXT_LR_SCREEN_HEIGHT / 2;
static unsigned int setup_mouse_buttons = 0;
static boolean setup_have_pointer = false;
static int setup_pointer_x, setup_pointer_y;

static boolean IsModifier(int key)
{
    return key == KEY_RSHIFT || key == KEY_RCTRL
        || key == KEY_LALT || key == KEY_RALT;
}

// The character typed by a key: a US keyboard, like in the game.
static int SetupTypedChar(int key)
{
    if (key < ' ' || key >= 0x7f)
    {
        return 0;
    }

    if (setup_keydown[KEY_RSHIFT] && key < (int) arrlen(shiftxform))
    {
        return shiftxform[key];
    }

    return key;
}

static void SetupKeyPressed(int key)
{
    TXT_LR_PushEvent(key, SetupTypedChar(key));
    TXT_LR_ShowMouse(0);
}

static void PollSetupKeys(unsigned int now_ms)
{
    boolean now[NUM_DOOM_KEYS];
    boolean any_key = false;
    size_t i;
    int key;

    memset(now, 0, sizeof(now));

    for (i = 0; i < arrlen(keymap); ++i)
    {
        if (input_state_cb(0, RETRO_DEVICE_KEYBOARD, 0, keymap[i].retrok))
        {
            now[keymap[i].key] = true;
            any_key = true;
        }
    }

    // The frontend also turns some keys into gamepad buttons (arrows,
    // Enter, X, Z...): the gamepad is ignored while a key is held, so
    // that one press does not count twice.
    if (!any_key)
    {
        PollGamepad();

        for (i = 0; i < arrlen(setup_pad_keys); ++i)
        {
            if (PadPressed(setup_pad_keys[i].id))
            {
                now[setup_pad_keys[i].key] = true;
            }
        }

        if (pad.ly < -SETUP_STICK_THRESHOLD)
            now[KEY_UPARROW] = true;
        if (pad.ly > SETUP_STICK_THRESHOLD)
            now[KEY_DOWNARROW] = true;
        if (pad.lx < -SETUP_STICK_THRESHOLD)
            now[KEY_LEFTARROW] = true;
        if (pad.lx > SETUP_STICK_THRESHOLD)
            now[KEY_RIGHTARROW] = true;
    }

    // Modifiers first, so that the shift state is known for typed chars.
    for (key = 1; key < NUM_DOOM_KEYS; ++key)
    {
        if (IsModifier(key))
        {
            setup_keydown[key] = now[key];
        }
    }

    TXT_LR_SetModifiers(setup_keydown[KEY_RSHIFT], setup_keydown[KEY_RCTRL],
                        setup_keydown[KEY_LALT] || setup_keydown[KEY_RALT]);

    for (key = 1; key < NUM_DOOM_KEYS; ++key)
    {
        if (now[key] == setup_keydown[key])
        {
            continue;
        }

        setup_keydown[key] = now[key];

        if (now[key])
        {
            SetupKeyPressed(key);
            setup_repeat_key = key;
            setup_repeat_next_ms = now_ms + KEY_REPEAT_DELAY_MS;
        }
        else if (setup_repeat_key == key)
        {
            setup_repeat_key = 0;
        }
    }

    if (setup_repeat_key != 0 && setup_keydown[setup_repeat_key]
     && !IsModifier(setup_repeat_key)
     && (int) (now_ms - setup_repeat_next_ms) >= 0)
    {
        SetupKeyPressed(setup_repeat_key);
        setup_repeat_next_ms = now_ms + KEY_REPEAT_RATE_MS;
    }
}

static void PollSetupMouse(void)
{
    static const unsigned buttons[] =
    {
        RETRO_DEVICE_ID_MOUSE_LEFT,
        RETRO_DEVICE_ID_MOUSE_RIGHT,
        RETRO_DEVICE_ID_MOUSE_MIDDLE,
    };
    int dx, dy, px, py;
    size_t i;

    // Relative motion (also works while the frontend grabs the mouse).
    dx = input_state_cb(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X);
    dy = input_state_cb(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_Y);

    if (dx != 0 || dy != 0)
    {
        setup_mouse_x = BETWEEN(0, TXT_LR_SCREEN_WIDTH - 1, setup_mouse_x + dx);
        setup_mouse_y = BETWEEN(0, TXT_LR_SCREEN_HEIGHT - 1, setup_mouse_y + dy);
        TXT_LR_ShowMouse(1);
    }

    // Absolute position (the pointer, where the frontend offers it):
    // follows the system cursor or a touch screen exactly.
    px = input_state_cb(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_X);
    py = input_state_cb(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_Y);

    if (px > -0x8000 && py > -0x8000
     && (!setup_have_pointer || px != setup_pointer_x || py != setup_pointer_y))
    {
        if (setup_have_pointer)
        {
            setup_mouse_x = (px + 0x7fff) * TXT_LR_SCREEN_WIDTH / 0x10000;
            setup_mouse_y = (py + 0x7fff) * TXT_LR_SCREEN_HEIGHT / 0x10000;
            TXT_LR_ShowMouse(1);
        }

        setup_have_pointer = true;
        setup_pointer_x = px;
        setup_pointer_y = py;
    }

    TXT_LR_SetMousePosition(setup_mouse_x / (TXT_LR_SCREEN_WIDTH / 80),
                            setup_mouse_y / (TXT_LR_SCREEN_HEIGHT / 25));

    for (i = 0; i < arrlen(buttons); ++i)
    {
        boolean pressed = input_state_cb(0, RETRO_DEVICE_MOUSE, 0,
                                         buttons[i]) != 0;

        if (pressed && (setup_mouse_buttons & (1u << i)) == 0)
        {
            TXT_LR_PushMouseButton((int) i);
            TXT_LR_ShowMouse(1);
        }

        if (pressed)
            setup_mouse_buttons |= 1u << i;
        else
            setup_mouse_buttons &= ~(1u << i);
    }

    // The wheel scrolls what is under the mouse cursor.
    if (input_state_cb(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_WHEELUP))
    {
        TXT_LR_ShowMouse(1);
        TXT_LR_PushMouseButton(TXT_LR_WHEEL_UP);
    }

    if (input_state_cb(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_WHEELDOWN))
    {
        TXT_LR_ShowMouse(1);
        TXT_LR_PushMouseButton(TXT_LR_WHEEL_DOWN);
    }
}

// Called once per retro_run() while setup is shown.
void LR_InputPollSetup(unsigned int now_ms)
{
    if (input_poll_cb == NULL || input_state_cb == NULL)
    {
        return;
    }

    input_poll_cb();

    PollSetupKeys(now_ms);
    PollSetupMouse();
}

// Called when the game starts after setup: what is still held from
// setup (the key or button that launched the game) must not reach the
// game as a new press.
void LR_InputTakeHeldState(void)
{
    size_t i;

    if (input_poll_cb == NULL || input_state_cb == NULL)
    {
        return;
    }

    memset(keydown, 0, sizeof(keydown));

    for (i = 0; i < arrlen(keymap); ++i)
    {
        if (input_state_cb(0, RETRO_DEVICE_KEYBOARD, 0, keymap[i].retrok))
        {
            keydown[keymap[i].key] = true;
        }
    }

    repeat_key = 0;

    mouse_button_state = 0;

    if (input_state_cb(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_LEFT))
        mouse_button_state |= 1u << 0;
    if (input_state_cb(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_RIGHT))
        mouse_button_state |= 1u << 1;
    if (input_state_cb(0, RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_MIDDLE))
        mouse_button_state |= 1u << 2;

    pending_mouse_x = pending_mouse_y = 0;

    pad_ignored_buttons = 0;
    PollGamepad();
    pad_ignored_buttons = pad.buttons;
    pad_prev_buttons = 0;
    pad.buttons = 0;
}

// Applies the input core options that map to Crispy Doom variables.
void LR_InputApplyOptions(void)
{
    SetJoystickBindings();
    SetPadKeyBindings();

    // The Controls menu names what the extra buttons now do.
    if (memcmp(described_extra, lr_input_options.extra,
               sizeof(described_extra)) != 0)
    {
        SetInputDescriptors();
    }

    if (lr_input_options.keyboard_mouse != kbm_enabled)
    {
        LR_Log(RETRO_LOG_INFO, "Player 1 keyboard and mouse: %s\n",
               lr_input_options.keyboard_mouse ? "on" : "off");

        if (!lr_input_options.keyboard_mouse)
        {
            ReleaseKeyboard();
            ReleaseMouse();
        }

        kbm_enabled = lr_input_options.keyboard_mouse;
    }
}
