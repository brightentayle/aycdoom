//
// AYCDoom: Doom's skins in Heretic, Hexen and Strife (lr_skins.c). For
// the game's own files: it takes in the game's headers.
//

#ifndef LR_SKINS_H
#define LR_SKINS_H

#if defined(LR_ENGINE_HEXEN)
#include "h2def.h"
#elif defined(LR_ENGINE_STRIFE)
#include "doomdef.h"
#include "doomstat.h"
#else
#include "doomdef.h"
#endif

#include "i_sound.h"
#include "r_local.h"
#include "v_patch.h"

// Called by D_DoomMain(): the skins of a folder can be chosen (NULL: none).
void R_InitSkins(const char *dir);

// Called by D_DoomMain() once the sprites are set up: loads the skins
// chosen so far.
void R_SkinsReady(void);

// Chooses the skin of a player by name ("default" or unknown names: the
// game's own). Loads it if needed, unless the game has not started yet.
void R_SetPlayerSkin(int player, const char *name);

// The sprite frames to draw a thing with: those of its player's skin for
// the player's sprite (Hexen: the sprite of each class), otherwise the
// game's own.
spritedef_t *R_ThingSprites(const mobj_t *thing);

#if defined(LR_ENGINE_HEXEN)
// The number of the player whose skin draws a thing (for a player's speed
// shadow, that of the player), or -1.
int R_SkinPlayer(const mobj_t *thing);
#endif

// For Hexen's class screen: running frame 0 to 3 of a player's skin, seen
// from the front, and whether it is drawn flipped. NULL when the player
// has no skin (or the skin has no such frame).
patch_t *R_SkinFrontPatch(int player, int frame, boolean *flipped);

#if defined(LR_ENGINE_HEXEN)
// For the class screen: the colors to draw a skin in, in the box of a
// class, as the class's own graphics have them: the Fighter's gold, the
// Cleric's and the Mage's red, for the skin's blue (the Cleric's and the
// Mage's player 1 colors, which a skin has).
byte *R_SkinClassColors(int pclass);
#endif

// The sound of the skin of the player that a sound comes from (its mobj)
// that replaces sound sound_id, or NULL.
sfxinfo_t *R_SkinSound(const void *origin, int sound_id);

#endif
