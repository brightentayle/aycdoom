//
// AYCDoom - libretro port of Crispy Doom
//
// Hexen, as the shared libretro code drives it (lr_game.h). Built with
// the Hexen sources, into their object.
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

#include "h2def.h"
#include "i_cdmus.h"
#include "i_video.h"
#include "i_videohr.h"
#include "p_local.h"
#include "r_local.h"
#include "s_sound.h"
#include "am_map.h"

#include "lr_game.h"
#include "lr_private.h"
#include "lr_skins.h"
#include "lr_skinwad.h"

// The functions of the Hexen sources that only they declare.
void D_DoomMain(void);
void H2_RunFrame(void);
void H2_StartTitle(void);
void AM_LevelInit(boolean reinit);
void AM_initVariables(void);
void I_ReInitGraphics(int reinit);
void R_InitSkyMap(void);
void R_ExecuteSetViewSize(void);
void S_RestartSoundDevices(void);
void MN_SetMainMenuLayout(lr_menu_layout_t layout);

// ---------------------------------------------------------------------
// The platform functions that the core does not offer: CD audio, and the
// 640x480 graphical startup screen (never shown, i_videohr.c needs SDL).
// ---------------------------------------------------------------------

int I_CDMusInit(void)                { return -1; }
void I_CDMusPrintStartup(void)       { }
int I_CDMusPlay(int track)           { return -1; }
int I_CDMusStop(void)                { return -1; }
int I_CDMusResume(void)              { return -1; }
int I_CDMusSetVolume(int volume)     { return -1; }
int I_CDMusFirstTrack(void)          { return 0; }
int I_CDMusLastTrack(void)           { return 0; }
int I_CDMusTrackLength(int track)    { return 0; }

boolean I_SetVideoModeHR(void)                  { return false; }
void I_UnsetVideoModeHR(void)                   { }
void I_SetWindowTitleHR(const char *title)      { }
void I_ClearScreenHR(void)                      { }
void I_SlamBlockHR(int x, int y, int w, int h, const byte *src) { }
void I_SlamHR(const byte *buffer)               { }
void I_InitPaletteHR(void)                      { }
void I_SetPaletteHR(const byte *palette)        { }
void I_FadeToPaletteHR(const byte *palette)     { }
void I_BlackPaletteHR(void)                     { }
boolean I_CheckAbortHR(void)                    { return false; }

// ---------------------------------------------------------------------
// Video mode (Hi-Res Rendering, Aspect Ratio): applied after the frame,
// as the Crispness menu's toggles are (mn_menu.c).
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
    // [crispy] scale the sky for new resolution
    R_InitSkyMap();
    // [crispy] re-calculate automap coordinates
    AM_LevelInit(true);
    if (automapactive)
    {
        AM_initVariables();
    }
    // [crispy] refresh the status bar
    SB_state = -1;
    BorderNeedRefresh = true;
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

    MN_DeactivateMenu();
    H2_StartTitle();
}

// The core options that Hexen applies itself.
static void ApplyOptions(const lr_game_options_t *o)
{
    int i;

    vanilla_savegame_limit = o->vanilla_savegame_limit;
    vanilla_demo_limit = o->vanilla_demo_limit;

    for (i = 0; i < MAXPLAYERS; i++)
    {
        R_SetPlayerSkin(i, o->skin[i]);
    }

    MN_SetMainMenuLayout(o->menu_layout);
}

static boolean MenuActiveNow(void)
{
    // The questions (quit, end game...) are asked outside the menu: B
    // answers yes and Y no there too.
    return MenuActive || askforquit;
}

static int LocalPlayers(void)
{
    return 1;
}

const lr_game_t lr_game_hexen =
{
    "hexen",
    "Hexen",
    true,

    &leveltime,
    NULL,               // no DEHACKED
    NULL,

    D_DoomMain,
    H2_RunFrame,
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
