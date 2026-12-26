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
#include "st_start.h"
#include "am_map.h"

#include "lr_crispness.h"
#include "lr_game.h"
#include "lr_private.h"
#include "lr_split.h"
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
// 640x480 graphical startup screen of i_videohr.c (it needs SDL), which
// is below.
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

// ---------------------------------------------------------------------
// The graphical startup screen (core option General > Graphical Startup):
// Hexen draws it while it starts (st_start.c), which takes no time here,
// so what it draws is kept and shown once it has started: the screen
// fading in to the "orb" music, the notches one at a time with their
// ticks, then the game. Any key or button ends it.
// ---------------------------------------------------------------------

#define HR_WIDTH        640
#define HR_HEIGHT       480
#define HR_MAX_BLOCKS   64
#define HR_FADE_MS      500     // the fade in
#define HR_NOTCH_MS     70      // each notch after it
#define HR_HOLD_MS      700     // the full row of notches

static enum
{
    HR_OFF,
    HR_DRAWING,     // Hexen is starting and drawing it (I_SetVideoModeHR)
    HR_SHOWING,     // it shows (I_UnsetVideoModeHR: Hexen has started)
} hr_state;

static byte hr_screen[HR_WIDTH * HR_HEIGHT];
static byte hr_palette[16 * 3];             // 6 bits a component
static struct
{
    int x, y, w, h;
    const byte *src;
} hr_blocks[HR_MAX_BLOCKS];                 // the notches
static int hr_numblocks;
static int hr_shownblocks;
static unsigned hr_frame;

// A block of 4-bit pixels, in four planes of a bit each.
static void HR_DrawBlock(int x, int y, int w, int h, const byte *src)
{
    const byte *planes[4];
    int bit = 0;
    int i, x1, y1;

    for (i = 0; i < 4; ++i)
    {
        planes[i] = src + i * w * h / 8;
    }

    for (y1 = y; y1 < y + h; ++y1)
    {
        for (x1 = x; x1 < x + w; ++x1, ++bit)
        {
            byte pixel = 0;

            for (i = 0; i < 4; ++i)
            {
                pixel |= ((planes[i][bit / 8] >> (7 - bit % 8)) & 1) << i;
            }

            if (x1 >= 0 && x1 < HR_WIDTH && y1 >= 0 && y1 < HR_HEIGHT)
            {
                hr_screen[y1 * HR_WIDTH + x1] = pixel;
            }
        }
    }
}

boolean I_SetVideoModeHR(void)
{
    const int lump = W_CheckNumForName("STARTUP");

    // (ST_Init loads STARTUP, its palette then its picture, and plays ORB)
    if (lump < 0 || W_LumpLength(lump) < 16 * 3 + HR_WIDTH * HR_HEIGHT / 2
     || W_CheckNumForName("ORB") < 0)
    {
        return false;
    }

    memset(hr_screen, 0, sizeof(hr_screen));
    memset(hr_palette, 0, sizeof(hr_palette));
    hr_numblocks = 0;
    hr_state = HR_DRAWING;
    return true;
}

void I_UnsetVideoModeHR(void)
{
    if (hr_state == HR_DRAWING)
    {
        hr_state = HR_SHOWING;
        hr_shownblocks = 0;
        hr_frame = 0;
    }
}

void I_SlamBlockHR(int x, int y, int w, int h, const byte *src)
{
    if (hr_state == HR_DRAWING && hr_numblocks < HR_MAX_BLOCKS)
    {
        hr_blocks[hr_numblocks].x = x;
        hr_blocks[hr_numblocks].y = y;
        hr_blocks[hr_numblocks].w = w;
        hr_blocks[hr_numblocks].h = h;
        hr_blocks[hr_numblocks].src = src;
        ++hr_numblocks;
    }
}

void I_SlamHR(const byte *buffer)
{
    if (hr_state == HR_DRAWING)
    {
        HR_DrawBlock(0, 0, HR_WIDTH, HR_HEIGHT, buffer);
    }
}

void I_FadeToPaletteHR(const byte *palette)
{
    if (hr_state == HR_DRAWING)
    {
        memcpy(hr_palette, palette, sizeof(hr_palette));
    }
}

void I_SetWindowTitleHR(const char *title)      { }
void I_ClearScreenHR(void)                      { }
void I_InitPaletteHR(void)                      { }
void I_SetPaletteHR(const byte *palette)        { }
void I_BlackPaletteHR(void)                     { }
boolean I_CheckAbortHR(void)                    { return false; }

// A frame of the startup screen, while it shows; false once it is over.
static boolean HR_StartupFrame(void)
{
    const unsigned ms = (unsigned) ((uint64_t) hr_frame * 1000
                                    / LR_TimerGetFPS());
    uint32_t colors[16];
    boolean skip = false;
    event_t *ev;
    int fade, i;

    if (hr_state != HR_SHOWING)
    {
        return false;
    }

    // A key or a button ends it (the game gets none of them; I_StartTic
    // posts the gamepad's and the mouse's).
    I_StartTic();

    while ((ev = D_PopEvent()) != NULL)
    {
        if (ev->type == ev_keydown
         || ((ev->type == ev_mouse || ev->type == ev_joystick) && ev->data1))
        {
            skip = true;
        }
    }

    if (skip || ms >= HR_FADE_MS + hr_numblocks * HR_NOTCH_MS + HR_HOLD_MS)
    {
        hr_state = HR_OFF;
        return false;
    }

    ++hr_frame;

    // The notches due, with their ticks.
    while (hr_shownblocks < hr_numblocks
        && ms >= HR_FADE_MS + hr_shownblocks * HR_NOTCH_MS)
    {
        HR_DrawBlock(hr_blocks[hr_shownblocks].x, hr_blocks[hr_shownblocks].y,
                     hr_blocks[hr_shownblocks].w, hr_blocks[hr_shownblocks].h,
                     hr_blocks[hr_shownblocks].src);
        S_StartSound(NULL, SFX_STARTUP_TICK);
        ++hr_shownblocks;
    }

    fade = ms < HR_FADE_MS ? (int) (ms * 256 / HR_FADE_MS) : 256;

    for (i = 0; i < 16; ++i)
    {
        const uint32_t r = (hr_palette[i * 3] & 63) * 255 / 63 * fade / 256;
        const uint32_t g = (hr_palette[i * 3 + 1] & 63) * 255 / 63 * fade / 256;
        const uint32_t b = (hr_palette[i * 3 + 2] & 63) * 255 / 63 * fade / 256;

        colors[i] = (r << 16) | (g << 8) | b;
    }

    LR_VideoShowPicture(hr_screen, HR_WIDTH, HR_HEIGHT, colors);

    return true;
}

static void RunFrame(void)
{
    if (!HR_StartupFrame())
    {
        H2_RunFrame();
    }
}

// ---------------------------------------------------------------------
// Video mode (Hi-Res Rendering, Aspect Ratio) and Smooth Diminishing
// Lighting: applied after the frame, as the Crispness menu's toggles are
// (mn_menu.c).
// ---------------------------------------------------------------------

void R_InitLightTables(void);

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
    R_InitTrueColormaps(LevelUseFullBright ? "COLORMAP" : "FOGMAP");
#endif
    // [crispy] re-calculate the zlight[][] array
    R_InitLightTables();
    // [crispy] re-calculate the scalelight[][] array
    R_ExecuteSetViewSize();

    // [AYCDoom] the status bar and the view border again: no menu closes
    // over them here to redraw them
    SB_state = -1;
    BorderNeedRefresh = true;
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

// Visuals > Smooth Diminishing Lighting changed (lr_crispness_hexen.c).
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
    LR_CrispnessReapply();
}

// Back from setup: its Level Warp choice (the class, skill and map, as
// -class, -skill and -warp do at startup, but the map's own number), a
// demo to record or replay, or the title screen.
static void LeaveSetup(const lr_warp_t *warp)
{
    ReloadConfig();

    advancedemo = false;
    demoplayback = false;
    gameaction = ga_nothing;
    level_timelimit = 0;
    fraglimit = 0;

    if (warp == NULL || warp->mode == LR_WARP_REPLAY)
    {
        nomonsters = false;
        respawnparm = false;
        crispy->fast = false;

        if (warp != NULL)
        {
            G_LibretroPlayDemo(warp->demo);
            return;
        }

        H2_StartTitle();
        return;
    }

    // (for the games started from now on too, as the command line's)
    nomonsters = warp->nomonsters;
    respawnparm = warp->respawn;
    crispy->fast = warp->fast;

    PlayerClass[consoleplayer] = BETWEEN(PCLASS_FIGHTER, PCLASS_MAGE,
                                         warp->player_class);

    // Record a demo: its players (their classes as Setup's) and game mode
    if (warp->mode == LR_WARP_RECORD)
    {
        G_LibretroRecordDemo(warp->skill, 1, warp->map, warp->players,
                             warp->gamemode);
        return;
    }
    // the local players (Setup's Multiplayer items) and their classes,
    // Level Warp's time and frag limits
    G_SetLocalPlayers(local_players, local_gamemode);
    SB_SetClassData();
    SB_state = -1;
    level_timelimit = warp->timelimit;
    fraglimit = warp->fraglimit;

    G_StartNewInit();
    G_InitNew(warp->skill, 1, warp->map);
}

// The core options that Hexen applies itself.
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

    MN_SetMainMenuLayout(o->menu_layout);
    split_layout_2p = o->split2p;
    graphical_startup = o->graphical_startup;
    alt_gauntlet = o->alt_gauntlet;

    // Visuals > Graphic Detail (DOOM's Options menu item)
    if (detailLevel != o->detail)
    {
        detailLevel = o->detail;
        R_SetViewSize(BETWEEN(3, 11, screenblocks), detailLevel);
    }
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
    RunFrame,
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
    MN_LibretroMenuAtTop,
    LocalPlayers,
    LR_TurnTap,         // the quick turn (lr_turn.c)
    LR_StickTurnTap,
    LR_Turn180,
};
