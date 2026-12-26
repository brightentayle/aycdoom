//
// AYCDoom - libretro port of Crispy Doom
//
// The games of the core: Doom, Heretic, Hexen and Strife.
//
// Each game is built from its own sources (src/doom, src/heretic,
// src/hexen, src/strife) into one object of its own, in which all of its
// names stay (Makefile.libretro): the four games define the same ones
// (players, G_Ticker, D_DoomMain...). The only name an object shows is
// its lr_game_t, through which the shared libretro code (libretro.c,
// lr_input.c...) drives the game that runs. The game's sources call the
// shared code directly (LR_*, the I_* platform functions, w_wad.c...).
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

#ifndef AYCDOOM_LR_GAME_H
#define AYCDOOM_LR_GAME_H

#include "doomtype.h"
#include "deh_defs.h"
#include "m_fixed.h"

#include "lr_private.h"

// The players that can share the screen (Doom), and the ports the core
// reads gamepads from for them.
#define LR_MAXLOCALPLAYERS 16

// The longest skin name, terminating zero included.
#define LR_SKIN_NAME_LEN 32

// Core option HUD/Menus > Main Menu Layout: the items of the main menu.
typedef enum
{
    LR_MENU_LAYOUT_DEFAULT,  // the game's own
    LR_MENU_LAYOUT_DOOM,     // New Game, Options, Load Game, Save Game,
                             // Read This!, Quit Game
    LR_MENU_LAYOUT_DOOM2,    // the same without Read This!
    LR_MENU_LAYOUT_RAVEN,    // Heretic and Hexen: New Game, Options, Game
                             // Files (Load Game, Save Game), Info, Quit Game
} lr_menu_layout_t;

// Core options Multiplayer > 2P, 3P, 4P and 8P Screen Layout (DOOM's
// d_split.c, lr_splitview.h).
typedef enum
{
    LR_SPLIT_HORIZONTAL,     // 2P: player 1 above, player 2 below; 3P:
                             // player 1 above, the others below; 4P:
                             // quarters
    LR_SPLIT_VERTICAL,       // side by side
    LR_SPLIT_HEADTOHEAD,     // 4P and 8P: the faces in the middle
    LR_SPLIT_BOXED,          // 8P: two rows of four
} lr_split_layout_t;

// The core options that a game applies itself (ApplyOptions); a game
// leaves out those it has no use for.
typedef struct
{
    boolean quickturn;              // Double-Tap for 180 Turn
    int quickturn_window;           // Double-Tap Sensitivity, ms
    boolean sr50;                   // Always Run: SR50
    boolean shorttics;              // Shorttic Turning
    boolean vanilla_savegame_limit;
    boolean vanilla_demo_limit;
    lr_menu_layout_t menu_layout;
    boolean black_borders;
    boolean fix_intermission_delay;
    char skin[LR_MAXLOCALPLAYERS][LR_SKIN_NAME_LEN];
    boolean skin_doompal;           // Preserve Original PLAYPAL
    lr_split_layout_t split2p;
    lr_split_layout_t split3p;      // DOOM: 3P, 4P, 8P Screen Layout
    lr_split_layout_t split4p;
    lr_split_layout_t split8p;
    boolean spawn_shotgun;          // Spawn With Shotgun
    boolean keep_keys;              // Keep Keys on Death
    boolean keep_weapons;           // Keep Weapons on Death
    boolean graphical_startup;      // Hexen: Graphical Startup
    int detail;                     // Heretic, Hexen, Strife: Graphic
                                    // Detail (0 High, 1 Low, 2 Potato)
    boolean alt_gauntlet;           // Hexen: Alt. Gauntlet Animation
} lr_game_options_t;

//
// Gamepads of the players after player 1 (filled in by lr_input.c, read
// when the game builds their ticcmds).
//

enum
{
    LP_FIRE       = 1 << 0,
    LP_USE        = 1 << 1,
    LP_STRAFE     = 1 << 2,
    LP_RUN        = 1 << 3,
    LP_JUMP       = 1 << 4,
    LP_PREVWEAPON = 1 << 5,
    LP_NEXTWEAPON = 1 << 6,
    LP_AUTORUN    = 1 << 8,
    LP_AUTOMAP    = 1 << 9,
    LP_TURNLEFT   = 1 << 10, // D-pad left and right
    LP_TURNRIGHT  = 1 << 11,

    // L2 held as Shift, in the games with an inventory (Heretic, Hexen):
    // the inventory and flying (or looking), as player 1's (lr_input.c)
    LP_INVLEFT    = 1 << 13, // D-pad left
    LP_INVRIGHT   = 1 << 14, // D-pad right
    LP_USEARTIFACT = 1 << 15, // R2
    LP_FLYUP      = 1 << 16, // D-pad up
    LP_FLYDOWN    = 1 << 17, // D-pad down
    LP_FLYCENTER  = 1 << 18, // L3
};

typedef struct
{
    unsigned int held;     // LP_* buttons held
    unsigned int pressed;  // LP_* presses not yet seen by the game
    fixed_t turn;          // right stick X, -FRACUNIT (left) to FRACUNIT
    fixed_t move;          // left stick Y and D-pad, -FRACUNIT (forward) to FRACUNIT
    fixed_t strafe;        // left stick X, -FRACUNIT (left) to FRACUNIT
    fixed_t look;          // right stick Y, -FRACUNIT (up) to FRACUNIT
} localpad_t;

extern localpad_t localpads[LR_MAXLOCALPLAYERS];   // lr_input.c

// What lists the skins of a folder calls for each one.
typedef void (*lr_skin_list_cb_t)(const char *value, const char *label,
                                  void *data);

//
// A game, as the shared code sees it. Functions a game has no use for are
// NULL.
//

typedef struct
{
    // "doom", "heretic", "hexen" or "strife"; and how the core names it.
    const char *name;
    const char *title;

    // The game has an inventory and flight (Heretic, Hexen; Strife has
    // no flight): the gamepad's L2 is Shift rather than Run (see
    // lr_input.c), and the D-pad turns with the turn keys (these games
    // have no D-pad turn buttons).
    boolean inventory;

    // The game's variables that the shared Crispy Doom code reads: the
    // tics of the level (d_loop.c), the DEHACKED tables (deh_main.c,
    // NULL for a game without DEHACKED).
    int *leveltime;
    deh_section_t **deh_section_types;
    const char **deh_signatures;

    // Starts the game, up to its main loop (D_DoomMain).
    void (*Main)(void);

    // One iteration of the main loop, once per retro_run().
    void (*RunFrame)(void);

    // Quick Menu > Restart: the game goes back to its title screen.
    void (*Restart)(void);

    // "Boot Into Setup": a reset brings setup back in front of the game,
    // which stops and saves its settings (EnterSetup), then starts again
    // from setup's choice (LeaveSetup: a warp, or NULL for the title
    // screen), or reads its settings again before the content closes
    // (ReloadConfig).
    void (*EnterSetup)(void);
    void (*LeaveSetup)(const lr_warp_t *warp);
    void (*ReloadConfig)(void);

    // The demo of Setup's "Record a demo" or "Replay a demo" is over:
    // back to setup.
    boolean (*DemoEnded)(void);

    // Before each frame: settings that wait for the end of a frame.
    void (*StartFrame)(void);

    // Core options that changed while the game runs: the picture
    // (Hi-Res Rendering, Aspect Ratio, Aspect Ratio Correction), the
    // sound devices, the game's own options, the Crispness options.
    void (*SetVideoMode)(int hires, int widescreen, int aspect_ratio_correct);
    void (*RestartSoundDevices)(void);
    void (*ApplyOptions)(const lr_game_options_t *options);
    void (*CrispnessUpdate)(void);

    // Gamma Correction changed crispy->gamma: the palette again, as the
    // game's gamma key (F11) makes it.
    void (*GammaChanged)(void);

    // Lists the skins of the game in a folder; returns their number.
    int (*ListSkins)(const char *dir, lr_skin_list_cb_t callback, void *data);

    // Input: the game's menu is open; it shows its main menu (or an info
    // screen), where Select closes it; the players of the game on this
    // machine (1 in single player); the quick turn of a turn key or
    // D-pad press (dir 1: left, -1: right) and of the turning stick
    // (G_TurnTap, G_StickTurnTap).
    boolean (*MenuActive)(void);
    boolean (*MenuAtTop)(void);
    int (*LocalPlayers)(void);
    void (*TurnTap)(int playernum, int dir, boolean strafing);
    void (*StickTurnTap)(int playernum, int *side, int turn,
                         boolean strafing);

    // The Turn 180 button (R3) of a player (0: player 1, the console
    // player): the quick turn of a double tap, to the left, whether
    // Double-Tap for 180 Turn is on or not (G_Turn180).
    void (*Turn180)(int playernum);
} lr_game_t;

extern const lr_game_t lr_game_doom;     // lr_doom.c
extern const lr_game_t lr_game_heretic;  // lr_heretic.c
extern const lr_game_t lr_game_hexen;    // lr_hexen.c
extern const lr_game_t lr_game_strife;   // lr_strife.c

// The game that runs (libretro.c).
extern const lr_game_t *lr_game;

#endif
