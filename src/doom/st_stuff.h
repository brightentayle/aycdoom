//
// Copyright(C) 1993-1996 Id Software, Inc.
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
// DESCRIPTION:
//	Status bar code.
//	Does the face/direction indicator animatin.
//	Does palette indicators as well (red pain/berserk, bright pickup)
//

#ifndef __STSTUFF_H__
#define __STSTUFF_H__

#include "doomtype.h"
#include "d_event.h"
#include "m_cheat.h"

// Size of statusbar.
// Now sensitive for scaling.
#define ST_HEIGHT	32
#define ST_WIDTH	ORIGWIDTH
#define ST_Y		(ORIGHEIGHT - ST_HEIGHT)

// [crispy] in non-widescreen mode WIDESCREENDELTA is 0 anyway
#define ST_WIDESCREENDELTA ((screenblocks >= CRISPY_HUD + 3 && (!automapactive || crispy->automapoverlay)) ? WIDESCREENDELTA : 0)

#define CRISPY_HUD 12

// [crispy] Demo Timer widget
extern void ST_DrawDemoTimer (const int time);
extern int defdemotics, deftotaldemotics;

//
// STATUS BAR
//

// Called by main loop.
boolean ST_Responder (event_t* ev);

// Called by main loop.
void ST_Ticker (void);

// Called by main loop.
void ST_Drawer (boolean fullscreen, boolean refresh);

// Called when the console player is spawned on each level.
void ST_Start (void);

#ifdef __LIBRETRO__
#include "d_player.h"
#include "v_patch.h"

// [AYCDoom] Local multiplayer: the palette of a player's view and the face
// of a local player, for the split screen views (with the translation to
// draw the face with: see R_SkinTranslation()).
int ST_PlayerPalette (player_t *player);
patch_t *ST_LocalFacePatch (int playernum, byte **translation);

// The straight face (STFST01) or the dead face (STFDEAD0) of a player's
// skin: the intermission's portraits.
patch_t *ST_SkinFacePatch (int playernum, boolean dead, byte **translation);
#endif

#ifdef __LIBRETRO__
void ST_Refresh (void);

// The face background of a player's color (STFB0...).
patch_t *ST_FaceBackground (int playernum);

// The sides of a cropped face box that keep the background's border.
#define FACEBOX_LEFT    1
#define FACEBOX_RIGHT   2
#define FACEBOX_TOP     4
#define FACEBOX_BOTTOM  8
#define FACEBOX_BORDERS (FACEBOX_LEFT | FACEBOX_RIGHT | FACEBOX_TOP \
                         | FACEBOX_BOTTOM)
// a background with no border at the bottom (the status bar's STFB): its
// top row there
#define FACEBOX_TOPATBOTTOM 16

// A face on its background (the background drawn at x - cx, y - cy, the
// face facedy below it) in a box of w by h at x, y: the part of them from
// cx, cy, with the background's border on the sides given (borders). The
// face (with its translation) may be NULL.
void ST_DrawFaceBox (int x, int y, int w, int h, int cx, int cy,
                     patch_t *back, patch_t *face, byte *translation,
                     int facedy, int borders);
#endif

// Called by startup code.
void ST_Init (void);

// [crispy] forcefully initialize the status bar backing screen
extern void ST_refreshBackground(boolean force);


extern pixel_t *st_backing_screen;
extern cheatseq_t cheat_mus;
extern cheatseq_t cheat_god;
extern cheatseq_t cheat_ammo;
extern cheatseq_t cheat_ammonokey;
extern cheatseq_t cheat_noclip;
extern cheatseq_t cheat_commercial_noclip;
extern cheatseq_t cheat_powerup[8]; // [crispy] idbehold0
extern cheatseq_t cheat_choppers;
extern cheatseq_t cheat_clev;
extern cheatseq_t cheat_mypos;


#endif
