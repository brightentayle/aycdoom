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

#include "config.h"
#include "doomstat.h"
#include "deh_main.h"
#include "m_config.h"
#include "m_saves.h"
#include "d_main.h"
#include "am_map.h"
#include "g_game.h"
#include "i_video.h"
#include "m_menu.h"
#include "r_local.h"
#include "s_sound.h"

#include "lr_crispness.h"
#include "lr_game.h"
#include "lr_private.h"
#include "lr_skins.h"
#include "lr_skinwad.h"
#include "lr_split.h"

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
void D_BindVariables(void);
void S_LibretroStopSounds(void);

// ---------------------------------------------------------------------
// Video mode (Hi-Res Rendering, Aspect Ratio) and Smooth Diminishing
// Lighting: applied after the frame, as the Crispness menu's toggles are
// (m_crispy.c).
// ---------------------------------------------------------------------

void R_InitLightTables(void);
void P_SegLengths(boolean contrast_only);

static boolean videomode_pending, smoothlight_pending;
static int pending_hires, pending_widescreen, pending_aspect;
static int pending_smoothlight;

static void ApplyVideoMode(void)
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

static void ApplySmoothLighting(void)
{
    if (!smoothlight_pending)
    {
        return;
    }

    smoothlight_pending = false;

    crispy->smoothlight = pending_smoothlight;

#ifdef CRISPY_TRUECOLOR
    // [crispy] re-calculate amount of colormaps and light tables
    R_InitColormaps();
#endif
    // [crispy] re-calculate the zlight[][] array
    R_InitLightTables();
    // [crispy] re-calculate the scalelight[][] array
    R_ExecuteSetViewSize();
    // [crispy] re-calculate fake contrast
    P_SegLengths(true);
}

static void FrameHook(void)
{
    ApplyVideoMode();
    ApplySmoothLighting();
}

// Every frame: the hook again, if another one (a screenshot) held the
// slot.
static void StartFrame(void)
{
    if ((videomode_pending || smoothlight_pending)
     && crispy->post_rendering_hook == NULL)
    {
        crispy->post_rendering_hook = FrameHook;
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

// Visuals > Smooth Diminishing Lighting changed (lr_crispness_strife.c).
void LR_SetSmoothLighting(int smoothlight)
{
    pending_smoothlight = smoothlight;
    smoothlight_pending = true;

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
    // (the demo of Setup's "Replay a demo" is over too)
    if (demorecording || singledemo)
    {
        G_CheckDemoStatus();
    }

    G_LibretroClearDemoEnd();

    if (paused)
    {
        paused = false;
        S_ResumeSound();
    }

    M_ClearMenus(0);
}

static void Restart(void)
{
    StopGame();
    D_StartTitle();
}

// "Boot Into Setup": setup comes in front of the game after a reset; the
// game stops, and leaves its settings in the configuration file for setup
// to read.
static void EnterSetup(void)
{
    StopGame();
    S_StopMusic();
    S_LibretroStopSounds();
    M_SaveDefaults();
}

// The game's settings again: setup bound its own copies of some of them,
// and may have saved new ones. The core options still come first.
static void ReloadConfig(void)
{
    M_SetConfigFilenames("strife.cfg", PROGRAM_PREFIX "strife.cfg");
    D_BindVariables();
    M_LoadDefaults();
    LR_ApplyCoreOptions();
    LR_CrispnessReapply();
}

// Back from setup: its Level Warp choice (as -warp and the monster
// options do at startup), a new game with nothing of the last one's maps,
// a demo to record or replay, or the title screen.
static void LeaveSetup(const lr_warp_t *warp)
{
    ReloadConfig();

    advancedemo = false;
    demoplayback = false;
    gameaction = ga_nothing;

    if (warp == NULL || warp->mode == LR_WARP_REPLAY)
    {
        nomonsters = false;
        respawnparm = false;
        fastparm = false;

        if (warp != NULL)
        {
            G_LibretroPlayDemo(warp->demo);
            return;
        }

        D_StartTitle();
        return;
    }

    // (for the games started from now on too, as the command line's)
    nomonsters = warp->nomonsters;
    respawnparm = warp->respawn;
    fastparm = warp->fast;

    // Record a demo: its players and game mode, no exit lock or limits
    if (warp->mode == LR_WARP_RECORD)
    {
        G_LibretroRecordDemo(warp->skill, 1, warp->map, warp->players,
                             warp->gamemode);
        return;
    }
    // (the players of Level Warp's Local players and Game mode, a
    // deathmatch's exit lock, the time and frag limits)
    timelimit = warp->exitlock;
    level_timelimit = warp->timelimit;
    fraglimit = warp->fraglimit;
    G_SetLocalPlayers(local_players, local_gamemode);

    ClearTmp();
    G_InitNew(warp->skill, warp->map);
}

// The core options that Strife applies itself.
static void ApplyOptions(const lr_game_options_t *o)
{
    int i;

    quickturn_enabled = o->quickturn;
    quickturn_window = o->quickturn_window;
    always_run_sr50 = o->sr50;

    vanilla_savegame_limit = o->vanilla_savegame_limit;
    vanilla_demo_limit = o->vanilla_demo_limit;

    for (i = 0; i < MAXPLAYERS; i++)
    {
        R_SetPlayerSkin(i, o->skin[i]);
    }

    M_SetMainMenuLayout(o->menu_layout);
    split_layout_2p = o->split2p;

    // Visuals > Graphic Detail (DOOM's Options menu item)
    if (detailLevel != o->detail)
    {
        detailLevel = o->detail;
        R_SetViewSize(BETWEEN(3, 11, screenblocks), detailLevel);
    }
}

// Gamma Correction: as the gamma key (m_menu.c), the tints kept.
static void GammaChanged(void)
{
#ifndef CRISPY_TRUECOLOR
    I_LR_ReapplyPalette();
#else
    R_InitColormaps();
    inhelpscreens = true;
    R_FillBackScreen();
    viewactive = false;
#endif
}

static boolean MenuActiveNow(void)
{
    return menuactive;
}

static int LocalPlayers(void)
{
    return localplayers;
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

    EnterSetup,
    LeaveSetup,
    ReloadConfig,
    G_LibretroDemoEnded,

    StartFrame,

    SetVideoMode,
    S_RestartSoundDevices,
    ApplyOptions,
    LR_CrispnessUpdate,
    GammaChanged,

    SkinWad_List,

    MenuActiveNow,
    M_LibretroMenuAtTop,
    LocalPlayers,
    LR_TurnTap,         // the quick turn (lr_turn.c)
    LR_StickTurnTap,
    LR_Turn180,
};
