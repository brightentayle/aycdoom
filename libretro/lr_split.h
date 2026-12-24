//
// AYCDoom: local multiplayer (splitscreen) in Heretic, Hexen and Strife,
// as in DOOM (src/doom/d_split.h). For the game's own files: it takes in
// the game's headers.
//
// The players of a local game are players 0 to localplayers - 1 (up to
// the game's players: four in Heretic, eight in Hexen and Strife). The
// game runs as a network game (netgame is true: co-operative or
// deathmatch rules, multiplayer things, respawning; Strife's network
// games are deathmatch only), with the comforts of a game on one machine:
// the menu pauses it, games can be saved and loaded, levels restarted.
// Player 1 has the keyboard, the mouse and the gamepad of port 1; the
// other players the gamepads of the next ports.
//
// Multiplayer demos are watched the same way, a view for each player in
// them.
//

#ifndef LR_SPLIT_H
#define LR_SPLIT_H

#ifdef __LIBRETRO__

#if defined(LR_ENGINE_HEXEN)
#include "h2def.h"
#elif defined(LR_ENGINE_STRIFE)
#include "doomdef.h"
#include "doomstat.h"
#else
#include "doomdef.h"
#endif

#include "d_ticcmd.h"
#include "lr_game.h"
#include "lr_splitview.h"

#define MAXLOCALPLAYERS MAXPLAYERS

// Setup's choices (Level Warp), kept in the configuration file: the
// players sharing the screen when a game starts, and the game mode of a
// local multiplayer game (Heretic and Hexen: the deathmatch value, 0
// co-operative, 1 deathmatch; Strife: 0 normal deathmatch, 1 items
// respawn, deathmatch 1 and 2). Hexen: the class of each player after
// player 1 (0 Fighter, 1 Cleric, 2 Mage; player 1's is the game's own
// choice).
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

#if defined(LR_ENGINE_HERETIC)
// g_game.c: core options Multiplayer > Keep Keys on Death, Keep Weapons on
// Death (Hexen's co-op players keep them as it is).
extern boolean keep_keys_on_death, keep_weapons_on_death;
#endif

// Setup's Level Warp: the minutes each level lasts, in any game mode; the
// frags a player reaches to end a deathmatch level; 0 for none. Neither
// acts in a demo. (Strife's own timelimit, the Exit lock, keeps the exits
// of its deathmatch levels shut for that long.)
extern int level_timelimit, fraglimit;

// At the start of each level (P_SpawnSpecials), then once a tic
// (P_UpdateSpecials; Hexen: P_Ticker): true when the level's time is up or
// a player has the frag limit, for the game to end the level.
void LR_StartLevelLimits(void);
boolean LR_LevelLimitReached(void);

// g_game.c

// Sets up the players of a new game: playeringame[], netgame, deathmatch
// (Hexen: PlayerClass[]). gamemode: as local_gamemode.
void G_SetLocalPlayers(int players, int gamemode);

// Builds the ticcmd of a local player after player 1 from its gamepad.
void G_BuildLocalTiccmd(ticcmd_t *cmd, int maketic, int player);

#if defined(LR_ENGINE_HEXEN)
// Sets up the players of a loaded game: those of the savegame (sv_save.c).
void G_SetLocalPlayersFromSave(void);
#elif defined(LR_ENGINE_STRIFE)
// A new game started from the main menu: single player, and Setup's
// Local players and Game mode back to 1 and Normal deathmatch.
void G_DeferedInitNewGame(skill_t skill, int map);
#else
// A new game started from the main menu: single player, and Setup's
// Local players and Game mode back to 1 and Co-operative (Hexen's is
// G_DeferredNewGame).
void G_DeferedInitNewGame(skill_t skill, int episode, int map);
#endif

// Setup's "Record a demo" and "Replay a demo": a new game recorded as
// the original game records it (with its local players; Hexen: player 1's
// class as PlayerClass[0] is, the others' as Setup's), a demo file played;
// true once the demo of either is over and the core goes back to setup,
// and clearing that; a demo being recorded saved (as the content closes).
void G_LibretroRecordDemo(int skill, int episode, int map, int numplayers,
                          int gamemode);
void G_LibretroPlayDemo(const char *path);
boolean G_LibretroDemoEnded(void);
void G_LibretroClearDemoEnd(void);
void G_LibretroSaveDemo(void);

// The inventory bar of a player is open (the player chooses an item;
// Strife: the bar shows for a while after the player moves through it).
boolean G_InventoryOpen(int playernum);

#if defined(LR_ENGINE_STRIFE)
// The inventory bar of a player shows (again) for a while.
void G_ShowInventory(int playernum);
#endif

// lr_split.c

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
// when a level starts (Strife: its messages are taken from the players
// here, before the HUD's ticker sees player 1's).
void D_SplitStart(void);
void D_SplitTicker(void);

#if defined(LR_ENGINE_STRIFE)
// A player's last message shows again (Show Last Message).
void D_SplitRefreshMessage(int playernum);
#endif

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

// sb_bar.c (Strife: st_stuff.c): the palette of a player's view; the HUD
// of a player's view (320x200 coordinates) in a style, returning the left
// edge of what it draws on the top line. The styles: the full HUD; its
// small numbers (five views or more); none (more than five players): the
// crosshair alone, and the inventory bar while it is open.
enum
{
    SPLITHUD_FULL,
    SPLITHUD_SMALL,
    SPLITHUD_NONE
};

int SB_PlayerPalette(const player_t *player);
int SB_DrawSplitHUD(int playernum, int vx, int vy, int vw, int vh,
                    int style);

#if defined(LR_ENGINE_HEXEN)
// sb_bar.c: the palette the Bloodscourge or the Wraithverge gives the view
// of a player on the split screen while it fires (0: none), as they give
// player 1's screen in a game of one (p_pspr.c).
void SB_SetWeaponPalette(const player_t *player, int palette);
#endif

#endif

#endif
