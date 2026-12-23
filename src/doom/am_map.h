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
//  AutoMap module.
//

#ifndef __AMMAP_H__
#define __AMMAP_H__

#include "d_event.h"
#include "m_fixed.h"
#include "m_cheat.h"

// Used by ST StatusBar stuff.
#define AM_MSGHEADER (('a'<<24)+('m'<<16))
#define AM_MSGENTERED (AM_MSGHEADER | ('e'<<8))
#define AM_MSGEXITED (AM_MSGHEADER | ('x'<<8))


// Called by main loop.
boolean AM_Responder (event_t* ev);

// Called by main loop.
void AM_Ticker (void);

// Called by main loop,
// called instead of view drawer if automap active.
void AM_Drawer (void);

// Called to force the automap to quit
// if the level is completed while it is up.
void AM_Stop (void);

#ifdef __LIBRETRO__
// [AYCDoom] Local multiplayer: automaps in split screen views.
void AM_SetSplitView (int width, int height);
void AM_DrawSplitView (int playernum, boolean own, int x, int y);

// The previous and next weapon buttons of a player after player 1 zoom
// their automap out (direction < 0) and in (> 0) while it is open.
void AM_SplitZoom (int playernum, int direction, boolean fast);

// Follow mode of the players' own automaps (the fire button toggles it),
// and the panning of those after player 1 while it is off.
void AM_SplitOpened (int playernum);
void AM_SplitToggleFollow (int playernum);
boolean AM_SplitFollowing (int playernum);
void AM_SplitPan (int playernum, fixed_t x, fixed_t y, boolean fast);
#endif

// [crispy] re-init in G_Responder on toggling spy mode (F12)
void AM_initVariables (void);

extern cheatseq_t cheat_amap;

extern int followplayer; // [crispy]

#endif
