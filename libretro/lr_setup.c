//
// AYCDoom - libretro port of Crispy Doom
//
// crispy-doom-setup inside the core ("Boot into Setup" core option).
//
// The setup program (src/setup) is built into the core without its
// gamepad and network parts: the gamepad is set up in the frontend's
// Controls menu, and network games are not available. This file provides
// what those parts and the program launcher (execute.c) offered to the
// rest of setup, and the interface used by libretro.c.
//
// This file is compiled like the setup sources (see lr_setup_names.h).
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

#include <stdlib.h>

#include "doomtype.h"
#include "i_joystick.h"
#include "m_config.h"
#include "m_controls.h"
#include "m_misc.h"
#include "net_petname.h"
#include "doom/d_englsh.h"

#include "textscreen.h"

#include "execute.h"
#include "joystick.h"
#include "mode.h"
#include "multiplayer.h"

#include "lr_private.h"

//
// joystick.c: the core binds its own copies of the gamepad variables,
// so that setup keeps them in the configuration file.
//

void BindJoystickVariables(void)
{
    I_BindJoystickVariables();
}

//
// multiplayer.c: player name and chat macros, kept in the configuration
// file.
//

static char *net_player_name;
static char *chat_macros[10];

void SetChatMacroDefaults(void)
{
    int i;
    const char *const defaults[] =
    {
        HUSTR_CHATMACRO0,
        HUSTR_CHATMACRO1,
        HUSTR_CHATMACRO2,
        HUSTR_CHATMACRO3,
        HUSTR_CHATMACRO4,
        HUSTR_CHATMACRO5,
        HUSTR_CHATMACRO6,
        HUSTR_CHATMACRO7,
        HUSTR_CHATMACRO8,
        HUSTR_CHATMACRO9,
    };

    // If the chat macros have not been set, initialize with defaults.

    for (i = 0; i < 10; ++i)
    {
        if (chat_macros[i] == NULL)
        {
            chat_macros[i] = M_StringDuplicate(defaults[i]);
        }
    }
}

void SetPlayerNameDefault(void)
{
    if (net_player_name == NULL)
    {
        net_player_name = NET_GetRandomPetName();
    }
}

void BindMultiplayerVariables(void)
{
    char buf[15];
    int i;

    M_BindStringVariable("player_name", &net_player_name);

    for (i = 0; i < 10; ++i)
    {
        M_snprintf(buf, sizeof(buf), "chatmacro%i", i);
        M_BindStringVariable(buf, &chat_macros[i]);
    }

    M_BindChatControls(4);
    key_multi_msgplayer[0] = 'g';
    key_multi_msgplayer[1] = 'i';
    key_multi_msgplayer[2] = 'b';
    key_multi_msgplayer[3] = 'r';
}

//
// execute.c: a libretro core does not start other programs.
//

boolean OpenFolder(const char *path)
{
    (void) path;
    return false;
}

//
// Interface to libretro.c
//

void LR_SetupStart(void)
{
    SETUP_Start();
}

int LR_SetupRunFrame(void)
{
    switch (SETUP_RunFrame())
    {
        case SETUP_LAUNCH:
            return LR_SETUP_LAUNCH;

        case SETUP_QUIT:
            return LR_SETUP_QUIT;

        default:
            return LR_SETUP_RUNNING;
    }
}

void LR_SetupShutdown(void)
{
    SETUP_Shutdown();
}
