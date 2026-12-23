//
// AYCDoom - libretro port of Crispy Doom
//
// Local multiplayer: players sharing one screen (splitscreen).
//
// The players of a local game are players 0 to localplayers - 1 (up to
// sixteen). The game runs as a network game (netgame is true: co-operative or
// deathmatch rules, multiplayer things, respawning), with the comforts of a
// game on one machine: the menu pauses it, games can be loaded, levels
// restarted. Player 1 has the keyboard, the mouse and the gamepad of port
// 1; players 2 to 16 the gamepads of ports 2 to 16.
//
// Multiplayer demos are watched the same way, a view for each player in
// them, their game running as recorded.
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

#ifndef __D_SPLIT__
#define __D_SPLIT__

#ifdef __LIBRETRO__

#include "doomtype.h"
#include "d_player.h"
#include "d_ticcmd.h"
#include "m_fixed.h"

#define MAXLOCALPLAYERS 16

// Setup's choices (Level Warp), kept in the configuration file: the
// players sharing the screen when a game starts (1 to 16), and the game
// mode of a local
// multiplayer game (the deathmatch value: 0 co-operative, 1 deathmatch,
// 2 deathmatch 2.0, 3 deathmatch 3.0).
extern int local_players;
extern int local_gamemode;

// The players of the game in progress that play on this machine: 1 in
// single player and in demos.
extern int localplayers;

#define LOCALGAME (localplayers > 1)

// True for a player of a local multiplayer game (its game logic; for the
// views, D_SplitPlayers).
#define IS_SPLIT_PLAYER(p) \
    (localplayers > 1 && (p) - players >= 0 && (p) - players < localplayers)

// Core option Multiplayer > 2P Screen Layout.
typedef enum
{
    SPLIT_HORIZONTAL,   // player 1 above, player 2 below
    SPLIT_VERTICAL,     // player 1 on the left, player 2 on the right
} split_layout_t;

extern split_layout_t split_layout_2p;

//
// Gamepads of the players after player 1 (filled in by the libretro
// input code, read when their ticcmds are built).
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
    LP_MESSAGE    = 1 << 7,  // show the last message again
    LP_AUTORUN    = 1 << 8,
    LP_AUTOMAP    = 1 << 9,
    LP_TURNLEFT   = 1 << 10, // D-pad left and right
    LP_TURNRIGHT  = 1 << 11,
    LP_SR50       = 1 << 12, // SR50 modifier: the right stick strafes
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

extern localpad_t localpads[MAXLOCALPLAYERS];

// g_game.c

// Sets up the players of a new game: playeringame[], netgame, deathmatch.
void G_SetLocalPlayers(int players, int gamemode);

// Setup's demos (g_game.c): the demo of "Record a demo" or "Replay a
// demo" is over and the core goes back to setup, or not (a reset), and
// something vanilla DOOM could not play back is in the demo recording
// (what: a string constant, a toast once per demo).
boolean G_LibretroDemoEnded(void);
void G_LibretroClearDemoEnd(void);
void G_NotVanillaInDemo(const char *what);

// Builds the ticcmd of a local player after player 1 from its gamepad.
void G_BuildLocalTiccmd(ticcmd_t *cmd, int maketic, int player);

// d_split.c

// The players shown on the screen, a view each: those of a local game, or
// of a multiplayer demo (up to MAXSPLITVIEWS). Fills in list (when not
// NULL) and returns their number, 0 when the screen is not split.
int D_SplitPlayers(int *list);

// True while the screen is split (a local game or a multiplayer demo shows
// a level).
boolean D_SplitActive(void);

// True for a player with a view of their own on the split screen.
boolean D_SplitPlayerShown(int playernum);

// True with five players or more on the screen: short messages, none about
// pickups (P_TouchSpecialThing).
boolean D_SplitShortMessages(void);

// The player of the first view, whose automap is the automap's own.
int D_SplitFirstPlayer(void);

// Draws the views of the players and their HUDs (D_Display).
void D_SplitDrawer(void);

// The level is no longer drawn split: back to the full screen view.
void D_SplitLeave(void);

// Per player HUD messages and palettes, ticked with the game, cleared
// when a level starts.
void D_SplitStart(void);
void D_SplitTicker(void);

// Shows a player's last message again (Show Last Message).
void D_SplitRefreshMessage(int playernum);

// Automap of a player on the split screen (automapactive: any of them has
// one open).
boolean D_SplitAutomapOpen(int player);
void D_SplitToggleAutomap(int player);
void D_SplitCloseAutomap(int player);

#endif

#endif
