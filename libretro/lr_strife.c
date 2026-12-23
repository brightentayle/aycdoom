//
// AYCDoom - libretro port of Crispy Doom
//
// Strife, as the shared libretro code drives it (lr_game.h). Built with
// the Strife sources, into their object.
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

#include "doomstat.h"
#include "deh_main.h"
#include "am_map.h"
#include "g_game.h"
#include "i_video.h"
#include "m_menu.h"
#include "r_local.h"
#include "s_sound.h"

#include "lr_game.h"
#include "lr_private.h"
#include "lr_skins.h"
#include "lr_skinwad.h"

// The functions of the Strife sources that only they declare.
void D_DoomMain(void);
void D_RunFrame(void);
void D_StartTitle(void);
void EnableLoadingDisk(void);
void AM_LevelInit(boolean reinit);
void AM_initVariables(void);
void I_ReInitGraphics(int reinit);
void S_RestartSoundDevices(void);
void M_SetMainMenuLayout(lr_menu_layout_t layout);

// ---------------------------------------------------------------------
// Video mode (Hi-Res Rendering, Aspect Ratio): applied after the frame,
// as the Crispness menu's toggles are (m_crispy.c).
// ---------------------------------------------------------------------

static boolean videomode_pending;
static int pending_hires, pending_widescreen, pending_aspect;

static void VideoModeHook(void)
{
    if (!videomode_pending)
    {
        return;
    }

    videomode_pending = false;

    crispy->hires = pending_hires;
    crispy->widescreen = pending_widescreen;
    aspect_ratio_correct = pending_aspect;

    // [crispy] re-initialize framebuffers, textures and renderer
    I_ReInitGraphics(REINIT_FRAMEBUFFERS | REINIT_TEXTURES | REINIT_ASPECTRATIO);
    // [crispy] re-calculate framebuffer coordinates
    R_ExecuteSetViewSize();
    // [crispy] re-draw bezel
    R_FillBackScreen();
    // [crispy] re-calculate disk icon coordinates
    EnableLoadingDisk();
    // [crispy] re-calculate automap coordinates
    AM_LevelInit(true);
    if (automapactive)
    {
        AM_initVariables();
    }
    setsizeneeded = true;
}

// Every frame: the hook again, if another one (a screenshot) held the
// slot.
static void StartFrame(void)
{
    if (videomode_pending && crispy->post_rendering_hook == NULL)
    {
        crispy->post_rendering_hook = VideoModeHook;
    }
}

static void SetVideoMode(int hires, int widescreen, int aspect)
{
    pending_hires = hires;
    pending_widescreen = widescreen;
    pending_aspect = aspect;
    videomode_pending = true;

    StartFrame();
}

// ---------------------------------------------------------------------
// The game
// ---------------------------------------------------------------------

// "Restart" in the frontend: back to the title screen, like "End Game".
static void Restart(void)
{
    if (demorecording)
    {
        G_CheckDemoStatus();
    }

    if (paused)
    {
        paused = false;
        S_ResumeSound();
    }

    M_ClearMenus(0);
    D_StartTitle();
}

// The core options that Strife applies itself.
static void ApplyOptions(const lr_game_options_t *o)
{
    int i;

    vanilla_savegame_limit = o->vanilla_savegame_limit;
    vanilla_demo_limit = o->vanilla_demo_limit;

    for (i = 0; i < MAXPLAYERS; i++)
    {
        R_SetPlayerSkin(i, o->skin[i]);
    }

    M_SetMainMenuLayout(o->menu_layout);
}

static boolean MenuActiveNow(void)
{
    return menuactive;
}

static int LocalPlayers(void)
{
    return 1;
}

const lr_game_t lr_game_strife =
{
    "strife",
    "Strife",
    true,

    &leveltime,
    deh_section_types,
    deh_signatures,

    D_DoomMain,
    D_RunFrame,
    Restart,

    NULL,               // no setup yet
    NULL,
    NULL,
    NULL,

    StartFrame,

    SetVideoMode,
    S_RestartSoundDevices,
    ApplyOptions,
    NULL,               // the Crispness menu is the game's own

    SkinWad_List,

    MenuActiveNow,
    LocalPlayers,
    NULL,               // no quick turn
    NULL,
};
