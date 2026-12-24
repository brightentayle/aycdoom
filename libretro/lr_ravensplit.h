//
// AYCDoom: local multiplayer (splitscreen) in Heretic and Hexen, as in DOOM
// (src/doom/d_split.h). For the game's own files: it takes in the game's
// headers.
//
// The players of a local game are players 0 to localplayers - 1 (up to
// the game's players: four in Heretic, eight in Hexen). The game runs as a
// network game (netgame is true: co-operative or deathmatch rules,
// multiplayer things, respawning), with the comforts of a game on one
// machine: the menu pauses it, games can be saved and loaded, levels
// restarted. Player 1 has the keyboard, the mouse and the gamepad of
// port 1; the other players the gamepads of the next ports.
//
// Multiplayer demos are watched the same way, a view for each player in
// them.
//

#ifndef LR_RAVENSPLIT_H
#define LR_RAVENSPLIT_H

#ifdef __LIBRETRO__

#if defined(LR_ENGINE_HEXEN)
#include "h2def.h"
#else
#include "doomdef.h"
#endif

#include "d_ticcmd.h"
#include "lr_game.h"
#include "lr_splitview.h"

#define MAXLOCALPLAYERS MAXPLAYERS

// Setup's choices (Level Warp), kept in the configuration file: the
// players sharing the screen when a game starts, and the game mode of a
// local multiplayer game (the deathmatch value: 0 co-operative, 1
// deathmatch; Hexen: 0, 1). Hexen: the class of each player after player
// 1 (0 Fighter, 1 Cleric, 2 Mage; player 1's is the game's own choice).
extern int local_players;
extern int local_gamemode;
#if defined(LR_ENGINE_HEXEN)
extern int local_classes[MAXPLAYERS];
#endif

// The players of the game in progress that play on this machine: 1 in
// single player and in demos.
extern int localplayers;

#define LOCALGAME (localplayers > 1)

// True for a player of a local multiplayer game.
#define IS_SPLIT_PLAYER(p) \
    (localplayers > 1 && (p) - players >= 0 && (p) - players < localplayers)

// Core option Multiplayer > 2P Screen Layout.
extern lr_split_layout_t split_layout_2p;

// g_game.c

// Sets up the players of a new game: playeringame[], netgame, deathmatch
// (Hexen: PlayerClass[]).
void G_SetLocalPlayers(int players, int gamemode);

// Builds the ticcmd of a local player after player 1 from its gamepad.
void G_BuildLocalTiccmd(ticcmd_t *cmd, int maketic, int player);

#if defined(LR_ENGINE_HEXEN)
// Sets up the players of a loaded game: those of the savegame (sv_save.c).
void G_SetLocalPlayersFromSave(void);
#else
// A new game started from the main menu: single player, and Setup's
// Local players and Game mode back to 1 and Co-operative (Hexen's is
// G_DeferredNewGame).
void G_DeferedInitNewGame(skill_t skill, int episode, int map);
#endif

// The inventory bar of a player is open (the player chooses an item).
boolean G_InventoryOpen(int playernum);

// lr_ravensplit.c

// The players shown on the screen, a view each: those of a local game, or
// of a multiplayer demo. Fills in list (when not NULL) and returns their
// number, 0 when the screen is not split.
int D_SplitPlayers(int *list);

// True while the screen is split (a local game or a multiplayer demo shows
// a level).
boolean D_SplitActive(void);

// True for a player with a view of their own on the split screen.
boolean D_SplitPlayerShown(int playernum);

// The player of the first view.
int D_SplitFirstPlayer(void);

// Who hears a sound on the split screen (s_sound.c): the player it comes
// from, or the closest player on the screen. NULL when the screen is not
// split.
mobj_t *D_SplitListener(const mobj_t *origin);

// Draws the views of the players and their HUDs (D_Display).
void D_SplitDrawer(void);

// The level is no longer drawn split: back to the full screen view.
void D_SplitLeave(void);

// Per player HUD messages and palettes, ticked with the game, cleared
// when a level starts.
void D_SplitStart(void);
void D_SplitTicker(void);

// Automap of a player on the split screen (automapactive: any of them has
// one open).
boolean D_SplitAutomapOpen(int player);
void D_SplitToggleAutomap(int player);
void D_SplitCloseAutomap(int player);

// am_map.c: the automaps of the split screen views: their size (0, 0: the
// full screen automap); a player's drawn in its view at x, y (own: player
// 1's, the automap's own state). A player's automap zooms out (direction
// < 0), in (> 0) or not each tic while open.
void AM_SetSplitView(int width, int height);
void AM_DrawSplitView(int playernum, boolean own, int x, int y);
void AM_SplitZoom(int playernum, int direction);

// sb_bar.c: the palette of a player's view; the HUD of a player's view
// (320x200 coordinates; small: with five views or more), returning the
// left edge of what it draws on the top line.
int SB_PlayerPalette(const player_t *player);
int SB_DrawSplitHUD(int playernum, int vx, int vy, int vw, int vh,
                    boolean small);

#if defined(LR_ENGINE_HEXEN)
// sb_bar.c: the palette the Bloodscourge or the Wraithverge gives the view
// of a player on the split screen while it fires (0: none), as they give
// player 1's screen in a game of one (p_pspr.c).
void SB_SetWeaponPalette(const player_t *player, int palette);
#endif

#endif

#endif
