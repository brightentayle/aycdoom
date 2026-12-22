//
// AYCDoom: Doom Legacy skins (WAD files with an S_SKIN lump).
//
// A skin gives a player other sprites, other status bar faces and other
// sounds. The skins are read from a folder (for AYCDoom
// <system>/aycdoom/skins/doom-all/) and kept apart from the game's own
// lumps: none of their lumps can replace a lump of the game, and a skin's
// lumps are only loaded once it is chosen.
//

#ifndef __R_SKINS__
#define __R_SKINS__

#ifdef __LIBRETRO__

#include "doomtype.h"
#include "i_sound.h"
#include "r_defs.h"

// Room for a skin name, as stored in an option value.
#define SKIN_NAME_LEN 32

// The value for the game's own player graphics and sounds.
#define SKIN_DEFAULT_NAME "default"

// Called for each skin found by R_ListSkins(): the value is the skin's
// name in lower case (unique among the skins listed), the label the name
// as the skin gives it.
typedef void (*skin_list_cb_t)(const char *value, const char *label,
                               void *data);

// Lists the skins of the WAD files of a folder (sorted by file name, then
// in the order of their S_SKIN lumps). Skins of other games, and skins
// with a name already listed, are left out. Returns how many were listed.
// Needs nothing of the game: the core calls it before the game starts.
int R_ListSkins(const char *dir, skin_list_cb_t callback, void *data);

// Called by D_DoomMain(): the skins of a folder can be chosen (NULL: none).
void R_InitSkins(const char *dir);

// Called by D_DoomMain() once the sprites are set up: loads the skins
// chosen so far.
void R_SkinsReady(void);

// Chooses the skin of a player by name ("default" or unknown names: the
// game's own). Loads it if needed, unless the game has not started yet.
void R_SetPlayerSkin(int player, const char *name);

// Tells which skin a player has: 0 for none, or a number that stays the
// same while the player keeps that skin.
int R_PlayerSkinId(int player);

// The player whose skin a thing shows (-1: none): the player of a player's
// body or voodoo doll, or the player who left a corpse behind.
int R_MobjSkinPlayer(const struct mobj_s *mo);

// The sprite frames to draw for a thing with this sprite and frame,
// belonging to this player (-1: none): the player's skin for the player
// sprite, otherwise the game's own.
spritedef_t *R_PlayerSprites(int sprite, int frame, int player);

// A status bar face of a player's skin: the lump that replaces the face
// lump of this name ("STFST00"...), or -1.
int R_SkinFaceLump(int player, const char *facename);

// Skins > Preserve Original PLAYPAL: shows the skins' graphics in the
// colors they have in Doom's palette, whatever the game's palette.
void R_SetSkinDoomPalette(boolean on);

// The color translation to draw a lump of a skin (a sprite or a face) with:
// Doom's colors in the game's palette, after player color 'color' (0:
// green, 1: gray, 2: brown, 3: red, as MF_TRANSLATION, 4 to 7: players 5
// to 8, R_MobjColor()). NULL when none is
// needed: the lump is no skin's, the option is off, or the game has Doom's
// palette.
byte *R_SkinTranslation(int lump, int color);

// A sound of a player's skin that replaces sound sfx_id, or NULL.
sfxinfo_t *R_SkinSound(int player, int sfx_id);

// The player that a sound comes from: its mobj (or a voodoo doll of it),
// or its weapon sound source. -1 if none.
int R_SoundOriginPlayer(const void *origin);

#endif // __LIBRETRO__

#endif
