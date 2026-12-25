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

#include "lr_game.h"
#include "lr_private.h"
#include "lr_txt.h"

// From src/doom/g_game.c: a joyb_speed value at or above this means
// "always run" is enabled.
#define DOOM_MAX_JOY_BUTTONS 20

// The gamepads of players 2 to 16, read by the game (lr_game.h).
localpad_t localpads[LR_MAXLOCALPLAYERS];

// The game's menu is open.
#define menuactive (lr_game->MenuActive())

// The players of the game on this machine.
#define localplayers (lr_game->LocalPlayers != NULL \
                      ? lr_game->LocalPlayers() : 1)

#define MAXLOCALPLAYERS LR_MAXLOCALPLAYERS
#define LOCALGAME (localplayers > 1)

static retro_input_poll_t input_poll_cb;
static retro_input_state_t input_state_cb;
static boolean have_bitmasks;

// The gamepad (port 1 is not "None") and the keyboard and mouse (core
// option) as last applied.
static boolean pad_enabled = true;
static boolean kbm_enabled = true;

lr_input_options_t lr_input_options = { 15, false, true };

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
    VB_TURNLEFT   = 9,  // D-pad left and right, which turn as the turn
    VB_TURNRIGHT  = 10, // keys do
    VB_SR50       = 11, // R3 held: SR50 modifier

    // L2 held as Shift, in the games with an inventory (see UpdateShift)
    VB_INVLEFT    = 12, // D-pad left
    VB_INVRIGHT   = 13, // D-pad right
    VB_USEARTIFACT = 14, // R2
    VB_FLYUP      = 15, // D-pad up
    VB_FLYDOWN    = 16, // D-pad down
    VB_FLYCENTER  = 17, // L3: stop flying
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

// The buttons that accept and go back in the menu (B and Y). Held as the
// menu goes, they would use and jump in the game at once (B picking an
// answer in a Strife dialogue would start it again), so they are ignored
// until released, on every gamepad.
#define MENU_BUTTONS (PAD_BIT(RETRO_DEVICE_ID_JOYPAD_B) \
                    | PAD_BIT(RETRO_DEVICE_ID_JOYPAD_Y))

// menuactive at the last poll.
static boolean poll_menuactive;

// Presses of "one-shot" buttons are latched until the game has seen
// them, since the joystick is only polled when joywait has expired.
static unsigned int latched_vbuttons;

// L2 is Shift in the games with an inventory (lr_game->inventory): held,
// D-pad left and right scroll the inventory, R2 uses the item, D-pad up
// and down fly up and down, L3 stops flying. A button keeps the role it
// had when it was pressed, so that holding Fire or a direction carries on
// when L2 is pressed or let go: these are the buttons pressed with L2
// held.
static uint32_t pad_shifted;

#define SHIFT_BUTTONS (PAD_BIT(RETRO_DEVICE_ID_JOYPAD_LEFT)  \
                     | PAD_BIT(RETRO_DEVICE_ID_JOYPAD_RIGHT) \
                     | PAD_BIT(RETRO_DEVICE_ID_JOYPAD_UP)    \
                     | PAD_BIT(RETRO_DEVICE_ID_JOYPAD_DOWN)  \
                     | PAD_BIT(RETRO_DEVICE_ID_JOYPAD_R2)    \
                     | PAD_BIT(RETRO_DEVICE_ID_JOYPAD_L3))

// Game actions that are delivered as key presses (they have no joyb_*
// binding in Crispy Doom), and the key currently held for each.
typedef enum
{
    PK_ALWAYS,
    PK_RUN,     // L2 as Run: not in the games where it is Shift
    PK_PLAIN,   // unless pressed with Shift held
    PK_TURN,    // the D-pad turns with the turn keys in the games with an
                // inventory (they have no D-pad turn buttons), unless
                // pressed with Shift held
} padkey_when_t;

typedef struct
{
    unsigned pad_id;
    int *key_binding;
    padkey_when_t when;
    int held_key;
} padkey_t;

static padkey_t padkeys[] =
{
    { RETRO_DEVICE_ID_JOYPAD_L,     &key_menu_qsave,    PK_ALWAYS, 0 }, // Quick Save
    { RETRO_DEVICE_ID_JOYPAD_R,     &key_menu_qload,    PK_ALWAYS, 0 }, // Quick Load
    { RETRO_DEVICE_ID_JOYPAD_L2,    &key_speed,         PK_RUN,    0 }, // Run
    { RETRO_DEVICE_ID_JOYPAD_L3,    &key_toggleautorun, PK_PLAIN,  0 }, // Toggle Always Run
    { RETRO_DEVICE_ID_JOYPAD_LEFT,  &key_left,          PK_TURN,   0 }, // Turn Left
    { RETRO_DEVICE_ID_JOYPAD_RIGHT, &key_right,         PK_TURN,   0 }, // Turn Right
};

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

// The menu has gone since the last poll: the menu buttons held now are
// ignored until released.
static void IgnoreMenuButtons(void)
{
    if (poll_menuactive && !menuactive)
    {
        pad_ignored_buttons |= pad.buttons & MENU_BUTTONS;
        pad.buttons &= ~pad_ignored_buttons;
    }
}

static void PollGamepad(void)
{
    ReadPad(0, &pad);

    pad_ignored_buttons &= pad.buttons;
    pad.buttons &= ~pad_ignored_buttons;
    IgnoreMenuButtons();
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

// Held, and pressed with Shift held (PadShifted) or without (PadPlain).
static boolean PadShifted(unsigned id)
{
    return PadPressed(id) && (pad_shifted & PAD_BIT(id)) != 0;
}

static boolean PadPlain(unsigned id)
{
    return PadPressed(id) && (pad_shifted & PAD_BIT(id)) == 0;
}

// The buttons pressed since the last poll take the role that L2 gives
// them now; those let go lose theirs.
static void UpdateShift(void)
{
    const uint32_t pressed = pad.buttons & ~pad_prev_buttons & SHIFT_BUTTONS;
    const boolean shift = lr_game->inventory && !menuactive
                       && PadPressed(RETRO_DEVICE_ID_JOYPAD_L2);

    pad_shifted &= pad.buttons;

    if (shift)
    {
        pad_shifted |= pressed;
    }
    else
    {
        pad_shifted &= ~pressed;
    }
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

static boolean PadKeyHeld(const padkey_t *pk)
{
    switch (pk->when)
    {
        case PK_RUN:
            return !lr_game->inventory && PadPressed(pk->pad_id);

        case PK_PLAIN:
            return PadPlain(pk->pad_id);

        case PK_TURN:
            return lr_game->inventory && PadPlain(pk->pad_id);

        default:
            return PadPressed(pk->pad_id);
    }
}

// Actions delivered as key events: press and release the bound key,
// unless the keyboard (or another button) holds it too.
static void UpdatePadKeys(boolean active)
{
    size_t i;

    for (i = 0; i < arrlen(padkeys); ++i)
    {
        padkey_t *pk = &padkeys[i];
        boolean pressed = active && PadKeyHeld(pk);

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

// A key pressed and let go at once (quick save and quick load from the
// gamepads of players 2 to 16), unless the keyboard or a button holds it.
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
        // Menu: B accepts, Y goes back. Crispy Doom treats the fire and
        // use buttons as accept and back.
        if (PadJustPressed(RETRO_DEVICE_ID_JOYPAD_B))
            latched_vbuttons |= 1u << VB_FIRE;
        if (PadJustPressed(RETRO_DEVICE_ID_JOYPAD_Y))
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

// R3: held, the SR50 modifier (the right stick slides a mouse that
// strafes, see G_BuildTiccmd); pressed and let go without the right stick
// tilted, Show Last Message.
#define R3_STICK_THRESHOLD (25 * 32768 / 100)

static boolean r3_tap;

static void UpdateR3(void)
{
    if (menuactive)
    {
        r3_tap = false;
    }
    else if (PadPressed(RETRO_DEVICE_ID_JOYPAD_R3))
    {
        if (PadJustPressed(RETRO_DEVICE_ID_JOYPAD_R3))
        {
            r3_tap = true;
        }

        if (abs(pad.rx) > R3_STICK_THRESHOLD)
        {
            r3_tap = false;
        }
    }
    else if (r3_tap)
    {
        r3_tap = false;

        if (lr_game->RefreshMessage != NULL)
        {
            lr_game->RefreshMessage();
        }
        else
        {
            TapKey(key_message_refresh);
        }
    }
}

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
    int dpad_y = 0;

    latched_vbuttons = 0;

    // (the menu can go between two polls, with the tics of a frame)
    IgnoreMenuButtons();

    // The D-pad pressed without Shift: menu navigation, moving, turning.
    // Shift is off in the menu.
    if (PadPlain(RETRO_DEVICE_ID_JOYPAD_UP))    { dpad |= JOY_DIR_UP;    dpad_y -= FRACUNIT; }
    if (PadPlain(RETRO_DEVICE_ID_JOYPAD_DOWN))  { dpad |= JOY_DIR_DOWN;  dpad_y += FRACUNIT; }
    if (PadPlain(RETRO_DEVICE_ID_JOYPAD_LEFT))  dpad |= JOY_DIR_LEFT;
    if (PadPlain(RETRO_DEVICE_ID_JOYPAD_RIGHT)) dpad |= JOY_DIR_RIGHT;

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
        if (PadPlain(RETRO_DEVICE_ID_JOYPAD_R2)) vbuttons |= 1u << VB_FIRE;
        // B: Use / Strafe On, one button for both (it uses when pressed,
        // and strafes while held).
        if (PadPressed(RETRO_DEVICE_ID_JOYPAD_B))
            vbuttons |= (1u << VB_USE) | (1u << VB_STRAFE);
        if (PadPressed(RETRO_DEVICE_ID_JOYPAD_Y))  vbuttons |= 1u << VB_JUMP;
        if (PadPressed(RETRO_DEVICE_ID_JOYPAD_X))  vbuttons |= 1u << VB_PREVWEAPON;
        if (PadPressed(RETRO_DEVICE_ID_JOYPAD_A))  vbuttons |= 1u << VB_NEXTWEAPON;
        if (dpad & JOY_DIR_LEFT)  vbuttons |= 1u << VB_TURNLEFT;
        if (dpad & JOY_DIR_RIGHT) vbuttons |= 1u << VB_TURNRIGHT;
        if (PadPressed(RETRO_DEVICE_ID_JOYPAD_R3)) vbuttons |= 1u << VB_SR50;

        // Shift (the games with an inventory).
        if (PadShifted(RETRO_DEVICE_ID_JOYPAD_LEFT))  vbuttons |= 1u << VB_INVLEFT;
        if (PadShifted(RETRO_DEVICE_ID_JOYPAD_RIGHT)) vbuttons |= 1u << VB_INVRIGHT;
        if (PadShifted(RETRO_DEVICE_ID_JOYPAD_R2))    vbuttons |= 1u << VB_USEARTIFACT;
        if (PadShifted(RETRO_DEVICE_ID_JOYPAD_UP))    vbuttons |= 1u << VB_FLYUP;
        if (PadShifted(RETRO_DEVICE_ID_JOYPAD_DOWN))  vbuttons |= 1u << VB_FLYDOWN;
        if (PadShifted(RETRO_DEVICE_ID_JOYPAD_L3))    vbuttons |= 1u << VB_FLYCENTER;

        // Turning (right stick X; D-pad left/right as buttons, above),
        // moving (left stick Y, D-pad up/down), strafing (left stick X),
        // looking (right stick Y).
        ev.data2 = AxisToFixed(pad.rx);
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
// The gamepads of players 2 to 16 (ports 2 to 16), in a local multiplayer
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

    // R3 pressed, not yet with the right stick tilted (see UpdateR3).
    boolean r3_tap;

    // The turning stick pressed sideways (G_StickTurnTap).
    int stickside;

    // The buttons pressed with Shift (L2) held, in the games with an
    // inventory (as player 1's pad_shifted).
    uint32_t shifted;

    // The menu buttons held as the menu went (MENU_BUTTONS): ignored
    // until released.
    uint32_t ignored;
} localport_t;

static localport_t localports[MAXLOCALPLAYERS] = {
    { false }, { true }, { true }, { true }, { true }, { true }, { true }, { true },
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },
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
    lport->shifted = 0;
    lport->ignored = 0;
    ClearLocalPad(player);
}

// The pad of a player after player 1 in the games with an inventory
// (Heretic, Hexen, Strife): as player 1's (PostGamepadEvent), L2 is Shift:
// with it held, D-pad left and right move through the inventory, R2 uses
// the item, D-pad up and down fly up and down (or look up and down), L3
// stops flying (or centers the view); without it, D-pad left and right
// turn, R2 fires, L3 toggles always run. R3 tapped: Show Last Message (as
// player 1's, Strife's alone).
static void UpdateLocalShiftedPad(int player, uint32_t buttons,
                                  uint32_t pressed)
{
    localport_t *const lport = &localports[player];
    localpad_t *const lp = &localpads[player];
    const padstate_t *const lpad = &lport->pad;
    unsigned int held = 0;
    fixed_t dpad_y = 0;

#define HELD(id)    ((buttons & PAD_BIT(RETRO_DEVICE_ID_JOYPAD_ ## id)) != 0)
#define PRESSED(id) ((pressed & PAD_BIT(RETRO_DEVICE_ID_JOYPAD_ ## id)) != 0)
#define SHIFTED(id) (HELD(id) && (lport->shifted & PAD_BIT(RETRO_DEVICE_ID_JOYPAD_ ## id)) != 0)
#define PLAIN(id)   (HELD(id) && (lport->shifted & PAD_BIT(RETRO_DEVICE_ID_JOYPAD_ ## id)) == 0)
#define PRESSED_SHIFTED(id) (PRESSED(id) && SHIFTED(id))
#define PRESSED_PLAIN(id)   (PRESSED(id) && PLAIN(id))

    if (PLAIN(R2)) held |= LP_FIRE;
    if (HELD(B))   held |= LP_USE | LP_STRAFE;  // Use / Strafe On
    if (HELD(Y))   held |= LP_JUMP;
    if (HELD(X))   held |= LP_PREVWEAPON;  // held: automap zoom
    if (HELD(A))   held |= LP_NEXTWEAPON;

    if (PRESSED_PLAIN(R2)) lp->pressed |= LP_FIRE;  // automap follow mode
    if (PRESSED(X))        lp->pressed |= LP_PREVWEAPON;
    if (PRESSED(A))        lp->pressed |= LP_NEXTWEAPON;
    if (PRESSED_PLAIN(L3)) lp->pressed |= LP_AUTORUN;
    if (PRESSED(SELECT))   lp->pressed |= LP_AUTOMAP;

    // Shift
    if (PRESSED_SHIFTED(LEFT))  lp->pressed |= LP_INVLEFT;
    if (PRESSED_SHIFTED(RIGHT)) lp->pressed |= LP_INVRIGHT;
    if (PRESSED_SHIFTED(R2))    lp->pressed |= LP_USEARTIFACT;
    if (SHIFTED(UP))            held |= LP_FLYUP;
    if (SHIFTED(DOWN))          held |= LP_FLYDOWN;
    if (SHIFTED(L3))            held |= LP_FLYCENTER;

    // D-pad left and right, or the right stick pushed sideways, twice: a
    // quick turn (not while strafing).
    if (lr_game->TurnTap != NULL)
    {
        if (PRESSED_PLAIN(LEFT))   lr_game->TurnTap(player, 1, HELD(B));
        if (PRESSED_PLAIN(RIGHT))  lr_game->TurnTap(player, -1, HELD(B));
    }
    if (lr_game->StickTurnTap != NULL)
    {
        lr_game->StickTurnTap(player, &lport->stickside,
                              AxisToFixed(lpad->rx), HELD(B));
    }

    // Quick Save and Quick Load are the game's, whoever presses them.
    if (PRESSED(L))      TapKey(key_menu_qsave);
    if (PRESSED(R))      TapKey(key_menu_qload);

    if (PLAIN(UP))    dpad_y -= FRACUNIT;
    if (PLAIN(DOWN))  dpad_y += FRACUNIT;
    if (PLAIN(LEFT))  held |= LP_TURNLEFT;   // as the turn keys
    if (PLAIN(RIGHT)) held |= LP_TURNRIGHT;

    // R3 tapped without the right stick: Show Last Message (UpdateR3).
    if (HELD(R3))
    {
        if (PRESSED(R3))
        {
            lport->r3_tap = true;
        }

        if (abs(lpad->rx) > R3_STICK_THRESHOLD)
        {
            lport->r3_tap = false;
        }
    }
    else if (lport->r3_tap)
    {
        lport->r3_tap = false;
        lp->pressed |= LP_MESSAGE;
    }

#undef HELD
#undef PRESSED
#undef SHIFTED
#undef PLAIN
#undef PRESSED_SHIFTED
#undef PRESSED_PLAIN

    lp->held = held;
    lp->turn = AxisToFixed(lpad->rx);
    lp->move = BETWEEN(-FRACUNIT, FRACUNIT, AxisToFixed(lpad->ly) + dpad_y);
    lp->strafe = AxisToFixed(lpad->lx);
    lp->look = AxisToFixed(lpad->ry);

    if (lr_input_options.invert_look)
    {
        lp->look = -lp->look;
    }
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
    fixed_t dpad_y = 0;

#define HELD(id)    ((buttons & PAD_BIT(RETRO_DEVICE_ID_JOYPAD_ ## id)) != 0)
#define PRESSED(id) ((pressed & PAD_BIT(RETRO_DEVICE_ID_JOYPAD_ ## id)) != 0)

    // Shift: the buttons pressed now take the role that L2 gives them, as
    // player 1's (UpdateShift).
    lport->shifted &= buttons;

    if (lr_game->inventory && !menuactive && HELD(L2))
    {
        lport->shifted |= pressed & SHIFT_BUTTONS;
    }
    else
    {
        lport->shifted &= ~(pressed & SHIFT_BUTTONS);
    }

    if (PRESSED(START))
    {
        lport->latched_vbuttons |= 1u << VB_MENU;
    }

    if (menuactive)
    {
        // B accepts, Y goes back.
        if (PRESSED(B)) lport->latched_vbuttons |= 1u << VB_FIRE;
        if (PRESSED(Y)) lport->latched_vbuttons |= 1u << VB_USE;

        lport->r3_tap = false;
        ClearLocalPad(player);
        return;
    }

    // The games with an inventory: L2 is Shift (not Run), R3 no SR50, as
    // for player 1.
    if (lr_game->inventory)
    {
        UpdateLocalShiftedPad(player, buttons, pressed);
        return;
    }

    // The same buttons as player 1's gamepad.
    if (HELD(R2))  held |= LP_FIRE;
    if (HELD(B))   held |= LP_USE | LP_STRAFE;  // Use / Strafe On
    if (HELD(L2))  held |= LP_RUN;
    if (HELD(Y))   held |= LP_JUMP;
    if (HELD(X))   held |= LP_PREVWEAPON;  // held: automap zoom
    if (HELD(A))   held |= LP_NEXTWEAPON;

    if (PRESSED(R2))     lp->pressed |= LP_FIRE;  // automap follow mode
    if (PRESSED(X))      lp->pressed |= LP_PREVWEAPON;
    if (PRESSED(A))      lp->pressed |= LP_NEXTWEAPON;
    if (PRESSED(L3))     lp->pressed |= LP_AUTORUN;
    if (PRESSED(SELECT)) lp->pressed |= LP_AUTOMAP;

    // D-pad left and right, or the right stick pushed sideways, twice: a
    // quick turn (not while strafing: B, or R3 for the stick).
    if (lr_game->TurnTap != NULL)
    {
        if (PRESSED(LEFT))   lr_game->TurnTap(player, 1, HELD(B));
        if (PRESSED(RIGHT))  lr_game->TurnTap(player, -1, HELD(B));
    }
    if (lr_game->StickTurnTap != NULL)
    {
        lr_game->StickTurnTap(player, &lport->stickside,
                              AxisToFixed(lpad->rx), HELD(B) || HELD(R3));
    }

    // R3: held, the SR50 modifier; a tap without the right stick, Show
    // Last Message (as player 1's, UpdateR3).
    if (HELD(R3))
    {
        held |= LP_SR50;

        if (PRESSED(R3))
        {
            lport->r3_tap = true;
        }

        if (abs(lpad->rx) > R3_STICK_THRESHOLD)
        {
            lport->r3_tap = false;
        }
    }
    else if (lport->r3_tap)
    {
        lport->r3_tap = false;
        lp->pressed |= LP_MESSAGE;
    }

    // Quick Save and Quick Load are the game's, whoever presses them.
    if (PRESSED(L))      TapKey(key_menu_qsave);
    if (PRESSED(R))      TapKey(key_menu_qload);

    if (HELD(UP))    dpad_y -= FRACUNIT;
    if (HELD(DOWN))  dpad_y += FRACUNIT;
    if (HELD(LEFT))  held |= LP_TURNLEFT;   // as the turn keys
    if (HELD(RIGHT)) held |= LP_TURNRIGHT;

#undef HELD
#undef PRESSED

    lp->held = held;
    lp->turn = AxisToFixed(lpad->rx);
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

        lport->ignored &= lport->pad.buttons;

        if (poll_menuactive && !menuactive)
        {
            lport->ignored |= lport->pad.buttons & MENU_BUTTONS;
        }

        lport->pad.buttons &= ~lport->ignored;
        UpdateLocalPad(player);
        lport->prev_buttons = lport->pad.buttons;
    }
}

// Players 2 to 16 in the menu (M_LocalPadResponder): opening it, and while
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
    pad_shifted = 0;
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
    joybstrafeleft = -1;
    joybstraferight = -1;
    joybturnleft = VB_TURNLEFT;
    joybturnright = VB_TURNRIGHT;
    joybsr50 = VB_SR50;
    joybinvleft = VB_INVLEFT;
    joybinvright = VB_INVRIGHT;
    joybuseartifact = VB_USEARTIFACT;
    joybflyup = VB_FLYUP;
    joybflydown = VB_FLYDOWN;
    joybflycenter = VB_FLYCENTER;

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
// 2 to 16: the gamepads of players 2 to 16 of a local multiplayer game.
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

void LR_InputRegisterControls(void)
{
    // The keyboard and the mouse are no device type: player one always
    // has them, next to the gamepad. Ports 2 to 16 are players 2 to 16 of a
    // local multiplayer game (Setup: Level Warp, Local players).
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

#define DESC(port, id, text) \
    { port, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_ ## id, text }
#define ADESC(port, index, axis, text) \
    { port, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_ ## index, \
      RETRO_DEVICE_ID_ANALOG_ ## axis, text }
#define PORT_DESCRIPTORS(port, l2, r3) \
        DESC(port, UP,     "Move Forward"), \
        DESC(port, DOWN,   "Move Backward"), \
        DESC(port, LEFT,   "Turn Left"), \
        DESC(port, RIGHT,  "Turn Right"), \
        DESC(port, B,      "Use / Strafe On"), \
        DESC(port, Y,      "Jump"), \
        DESC(port, X,      "Previous Weapon"), \
        DESC(port, A,      "Next Weapon"), \
        DESC(port, SELECT, "Automap"), \
        DESC(port, START,  "Menu"), \
        DESC(port, L,      "Quick Save"), \
        DESC(port, R,      "Quick Load"), \
        DESC(port, L2,     l2), \
        DESC(port, R2,     "Fire"), \
        DESC(port, L3,     "Toggle Always Run"), \
        DESC(port, R3,     r3), \
        ADESC(port, LEFT,  X, "Strafe Left / Right"), \
        ADESC(port, LEFT,  Y, "Move Forward / Backward"), \
        ADESC(port, RIGHT, X, "Turn Left / Right"), \
        ADESC(port, RIGHT, Y, "Look Up / Down")

#define ALL_PORTS(l2, r3) \
        PORT_DESCRIPTORS(0, l2, r3),  PORT_DESCRIPTORS(1, l2, r3), \
        PORT_DESCRIPTORS(2, l2, r3),  PORT_DESCRIPTORS(3, l2, r3), \
        PORT_DESCRIPTORS(4, l2, r3),  PORT_DESCRIPTORS(5, l2, r3), \
        PORT_DESCRIPTORS(6, l2, r3),  PORT_DESCRIPTORS(7, l2, r3), \
        PORT_DESCRIPTORS(8, l2, r3),  PORT_DESCRIPTORS(9, l2, r3), \
        PORT_DESCRIPTORS(10, l2, r3), PORT_DESCRIPTORS(11, l2, r3), \
        PORT_DESCRIPTORS(12, l2, r3), PORT_DESCRIPTORS(13, l2, r3), \
        PORT_DESCRIPTORS(14, l2, r3), PORT_DESCRIPTORS(15, l2, r3)

    static const struct retro_input_descriptor descriptors[] =
    {
        ALL_PORTS("Run", "SR50 Modifier"),
        { 0, 0, 0, 0, NULL },
    };

    // The games with an inventory (Heretic, Hexen, Strife): L2 is Shift
    // (see UpdateShift), R3 shows the last message (no SR50 modifier), on
    // the gamepads of all 16 players.
    static const struct retro_input_descriptor shift_descriptors[] =
    {
        ALL_PORTS("Shift", "Show Last Message"),
        { 0, 0, 0, 0, NULL },
    };

#undef DESC
#undef ADESC
#undef PORT_DESCRIPTORS
#undef ALL_PORTS

    lr_environ_cb(RETRO_ENVIRONMENT_SET_CONTROLLER_INFO, (void *) ports);
    lr_environ_cb(RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS,
                  (void *) (lr_game->inventory ? shift_descriptors : descriptors));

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
        UpdateShift();
        LatchPadButtons();
        UpdatePadKeys(!menuactive);
        UpdateR3();
        pad_prev_buttons = pad.buttons;
    }

    PollLocalPads();
    poll_menuactive = menuactive;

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
// Gamepad: D-pad or left stick to move, B to select, Y (as in the game's
// menus) or Select to go back, X to clear a control, L and R to scroll a
// page.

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
    { RETRO_DEVICE_ID_JOYPAD_Y,     KEY_ESCAPE },
    { RETRO_DEVICE_ID_JOYPAD_SELECT, KEY_ESCAPE },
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

// Setup comes back in front of the game (a reset with "Boot Into
// Setup"): the game's keys are let go, and what is held now (the buttons
// of a reset hotkey) is not a new press for setup.
void LR_InputEnterSetup(void)
{
    size_t i;

    ReleaseAll();

    if (input_poll_cb == NULL || input_state_cb == NULL)
    {
        return;
    }

    input_poll_cb();
    memset(setup_keydown, 0, sizeof(setup_keydown));

    for (i = 0; i < arrlen(keymap); ++i)
    {
        if (input_state_cb(0, RETRO_DEVICE_KEYBOARD, 0, keymap[i].retrok))
        {
            setup_keydown[keymap[i].key] = true;
        }
    }

    PollGamepad();

    for (i = 0; i < arrlen(setup_pad_keys); ++i)
    {
        if (PadPressed(setup_pad_keys[i].id))
        {
            setup_keydown[setup_pad_keys[i].key] = true;
        }
    }

    setup_repeat_key = 0;
    setup_mouse_buttons = 0;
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
