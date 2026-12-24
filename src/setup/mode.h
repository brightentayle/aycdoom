//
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

#ifndef SETUP_MODE_H
#define SETUP_MODE_H

#include "d_mode.h"
#include "d_iwad.h"

typedef void (*GameSelectCallback)(void);
extern GameMission_t gamemission;

void SetupMission(GameSelectCallback callback);
void InitBindings(void);
const char *GetExecutableName(void);
const char *GetGameTitle(void);
const iwad_t **GetIwads(void);

#ifdef __LIBRETRO__
// [AYCDoom] crispy-doom-setup inside the libretro core (mainmenu.c)

typedef enum
{
    SETUP_RUNNING,    // setup is shown
    SETUP_LAUNCH,     // "Save parameters and launch DOOM" was chosen
    SETUP_QUIT,       // setup was quit
} setup_status_t;

// Opens the setup main menu.
void SETUP_Start(void);

// Handles the queued input and draws the screen: one frame.
setup_status_t SETUP_RunFrame(void);

// Shuts down the setup screen once setup has ended.
void SETUP_Shutdown(void);

// Saves the configuration and ends setup with SETUP_LAUNCH.
void SETUP_Launch(void);

// The game of the content ("doom", "heretic", "hexen" or "strife"):
// setup is that game's (lr_setup.c).
const char *LR_SetupGameName(void);
#endif

#endif /* #ifndef SETUP_MODE_H */

