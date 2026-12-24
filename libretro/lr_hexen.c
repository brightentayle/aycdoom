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

#include "config.h"
#include "h2def.h"
#include "i_cdmus.h"
#include "m_config.h"
#include "i_video.h"
#include "i_videohr.h"
#include "p_local.h"
#include "r_local.h"
#include "s_sound.h"
#include "am_map.h"

#include "lr_game.h"
#include "lr_private.h"
#include "lr_ravensplit.h"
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
void D_BindVariables(void);
void S_LibretroStop(void);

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
// The game stops (a demo being recorded is saved); the caller says what
// comes next.
static void StopGame(void)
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

    askforquit = false;
    MN_DeactivateMenu();
}

static void Restart(void)
{
    StopGame();
    H2_StartTitle();
}

// "Boot Into Setup": setup comes in front of the game after a reset; the
// game stops, and leaves its settings in the configuration file for setup
// to read.
static void EnterSetup(void)
{
    StopGame();
    S_LibretroStop();
    M_SaveDefaults();
}

// The game's settings again: setup bound its own copies of some of them,
// and may have saved new ones. The core options still come first.
static void ReloadConfig(void)
{
    M_SetConfigFilenames("hexen.cfg", PROGRAM_PREFIX "hexen.cfg");
    D_BindVariables();
    M_LoadDefaults();
    LR_ApplyCoreOptions();
}

// Back from setup: its Level Warp choice (the class, skill and map, as
// -class, -skill and -warp do at startup, but the map's own number), or
// the title screen.
static void LeaveSetup(const lr_warp_t *warp)
{
    ReloadConfig();

    advancedemo = false;
    demoplayback = false;
    gameaction = ga_nothing;

    if (warp == NULL || warp->mode != LR_WARP_LEVEL)
    {
        nomonsters = false;
        respawnparm = false;
        crispy->fast = false;
        H2_StartTitle();
        return;
    }

    // (for the games started from now on too, as the command line's)
    nomonsters = warp->nomonsters;
    respawnparm = warp->respawn;
    crispy->fast = warp->fast;

    PlayerClass[consoleplayer] = BETWEEN(PCLASS_FIGHTER, PCLASS_MAGE,
                                         warp->player_class);
    // the local players (Setup's Multiplayer items) and their classes
    G_SetLocalPlayers(local_players, local_gamemode);
    SB_SetClassData();
    SB_state = -1;

    G_StartNewInit();
    G_InitNew(warp->skill, 1, warp->map);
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
    split_layout_2p = o->split2p;
}

// Gamma Correction: as the gamma key (mn_menu.c), the tints kept.
static void GammaChanged(void)
{
#ifndef CRISPY_TRUECOLOR
    I_LR_ReapplyPalette();
#else
    R_InitTrueColormaps(LevelUseFullBright ? "COLORMAP" : "FOGMAP");
    BorderNeedRefresh = true;
    SB_state = -1;
#endif
}

static boolean MenuActiveNow(void)
{
    // The questions (quit, end game...) are asked outside the menu: B
    // answers yes and Y no there too.
    return MenuActive || askforquit;
}

static int LocalPlayers(void)
{
    return localplayers;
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

    EnterSetup,
    LeaveSetup,
    ReloadConfig,
    NULL,               // no setup demos

    StartFrame,

    SetVideoMode,
    S_RestartSoundDevices,
    ApplyOptions,
    NULL,               // the Crispness menu is the game's own
    GammaChanged,

    SkinWad_List,

    MenuActiveNow,
    LocalPlayers,
    NULL,               // no quick turn
    NULL,
};
