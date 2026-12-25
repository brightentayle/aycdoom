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

// The color of a player on the automap and in the tallies (the game's own
// for its players, then those of players up to sixteen). A box of a
// palette color, in the coordinates of the 320x200 screen.
int LR_PlayerColor(int playernum);
void LR_DrawColorBox(int x, int y, int w, int h, int color);

// The intermission of more players than the game's has room for (Heretic:
// 5 to 16; Hexen: 9 to 16): the players in the game; the deathmatch
// tally, the players as boxes of their colors across the top (victims)
// and down the left (killers), the frags of each of each other between
// them and each one's total at totalx (not while blink for the winners,
// a bit for each player; none with no totals); Heretic's co-operative tally, a row for each
// player (a box of their color, then their kills, items and secrets in
// percent, centred on columns[0 to 2]). All in the small font, in
// top..bottom (left..right: the first and last column).
#if defined(LR_ENGINE_HERETIC) || defined(LR_ENGINE_HEXEN)
int LR_TallyPlayers(void);
void LR_DrawDeathTally(int top, int left, int right, int bottom, int totalx,
                       const int *totals, unsigned int winners,
                       boolean blink);
#if defined(LR_ENGINE_HERETIC)
void LR_DrawCoopTally(int top, int bottom, const int *columns,
                      const int *kills, const int *items, const int *secrets);
#endif
#endif

// The spots of the players a level has no start for (more players than
// the map's starts, up to sixteen). Whether a player could stand on a spot
// (no wall or thing there); the spot k (from 0) near base, in *spot,
// false past the last one (spot->type: base's if it is one a player at
// height z on base could walk to and stand on, else 0); a spot next to a
// living player (the players before playernum first) that this one could
// walk to and stand on, as DOOM's P_FindSpotNextToPlayers (type, x, y and
// angle set in *spot).
boolean LR_SpotFree(const mapthing_t *spot);
boolean LR_SpotNear(const mapthing_t *base, fixed_t z, unsigned int k,
                    mapthing_t *spot);
boolean LR_FindSpotNextToPlayers(int playernum, mapthing_t *spot);

// True while a demo records, its first level included (Heretic and Hexen
// load it before demorecording is set).
boolean G_DemoRecording(void);

// G_CheckSpot (room at the spot for the player's body, then a teleport fog
// there) without the body picking up what is there or (Hexen) pushing a
// wall: the body tested at the start of a level has no player.
boolean LR_CheckSpot(int playernum, mapthing_t *spot);

// Players waiting for room to spawn, as DOOM's (src/doom/p_setup.c): a
// player of a local game whose spots are all taken (by other players,
// monsters...) does not spawn inside something, but waits at one of them
// for one to be free, the lower numbers first: its body is kept out of the
// blockmap and the sectors (not solid, not seen, not shot, no pickups),
// does not think, and its view shows no weapon and no HUD, only that it
// waits. Savegames keep it so, by its flags. LR_SpawnWaitingPlayer spawns
// the player of spot->type so; LR_WaitingPlayerSpawns (each tic, G_Ticker)
// puts it in the map where there is room, in a teleport fog.
boolean LR_PlayerWaiting(const player_t *player);
void LR_SpawnWaitingPlayer(mapthing_t *spot);
void LR_WaitingPlayerSpawns(int playernum);

// Where the player of a local deathmatch spawns (G_DeathMatchSpawnPlayer):
// a free deathmatch start at random (on maps with fewer than four, the
// player starts too), else the first free one in turn from the start of
// its turn (the players take turns over the starts: with four starts,
// player 5 has start 1), else waiting there.
void LR_DeathMatchSpawnPlayer(int playernum);

// The deathmatch starts a level uses of the count it has (set after its
// things are loaded): those past vanilla's limit (VANILLA_DM_STARTS) only
// with more than four players in the game, and not in a demo vanilla
// could play back the same (vanilla Hexen and Strife have up to eight
// players).
int LR_UsableDeathmatchStarts(int count);

#if !defined(LR_ENGINE_STRIFE)
// Where a dead co-op player comes back (G_DoReborn): its start, the other
// players' starts (as the game does), then (a local game, not while a demo
// records) next to another player and the deathmatch starts; else, in a
// local game, waiting at its start. False when the player is to spawn at
// its start all the same (inside something, as the game has it).
boolean LR_CoopRebornPlayer(int playernum);
#endif

// g_game.c

// Sets up the players of a new game: playeringame[], netgame, deathmatch
// (Hexen: PlayerClass[]). gamemode: as local_gamemode.
void G_SetLocalPlayers(int players, int gamemode);

// Builds the ticcmd of a local player after player 1 from its gamepad.
void G_BuildLocalTiccmd(ticcmd_t *cmd, int maketic, int player);

// lr_turn.c: DOOM's turning and strafing (src/doom/g_game.c). The quick
// turn ("Double-Tap for 180 Turn", Double-Tap Sensitivity): a turn key or
// D-pad press (dir 1: left, -1: right), or the turning stick of a player
// at turn (-FRACUNIT left to FRACUNIT right; *side: which way it is
// pressed), strafing: it strafes instead; the Turn 180 button (R3) of a
// player (0: player 1), whatever the option; this tic's part of a quick
// turn under way, in angleturn units; no quick turns (a new level).
// Always Run on SR50: a tic's strafing (side), running or not, turning or
// not, up to maxmove from the running sidemove runside.
extern boolean quickturn_enabled;
extern int quickturn_window;
extern boolean always_run_sr50;

void LR_TurnTap(int playernum, int dir, boolean strafing);
void LR_StickTurnTap(int playernum, int *side, int turn, boolean strafing);
void LR_Turn180(int playernum);
int LR_QuickTurnStep(int playernum);
void LR_ClearQuickTurns(void);
int LR_SR50Side(int side, int runside, int maxmove, boolean running,
                boolean turning);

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
// A player's last message shows again (Show Last Message: Enter).
void D_SplitRefreshMessage(int playernum);
#endif

// Short messages, as DOOM's (d_split.c), with five players or more on the
// split screen: none for pickups (P_TouchSpecialThing gives the player
// back the message they had); a locked door or switch says the key it
// needs, in color ("BLUE KEY?"), D_SplitKeyMessage() giving that in place
// of the game's message (key: Heretic's keytype_t, Hexen's lock less one,
// Strife's card_t); a secret found (Heretic) is "SECRET FOUND", a message
// like the others instead of one in the middle of the view.
boolean D_SplitShortMessages(void);
const char *D_SplitKeyMessage(const char *message, int key);

// A message shows in a player's view: with five views, in deathmatch, the
// frags make room for it on the top line (SB_DrawSplitHUD).
boolean D_SplitMessageShown(int playernum);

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
