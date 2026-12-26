//
// AYCDoom - libretro port of Crispy Doom
//
// Doom, as the shared libretro code drives it (lr_game.h). Built with the
// Doom sources, into their object.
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
#include "d_split.h"
#include "g_game.h"
#include "m_menu.h"
#include "r_local.h"
#include "r_skins.h"
#include "lr_skinwad.h"
#include "s_sound.h"
#include "wi_stuff.h"

#include "lr_game.h"
#include "lr_private.h"

// d_main.c
void D_DoomMain(void);
void D_RunFrame(void);

// The core options that Doom applies itself.
static void ApplyOptions(const lr_game_options_t *o)
{
    int i;

    quickturn_enabled = o->quickturn;
    quickturn_window = o->quickturn_window;
    always_run_sr50 = o->sr50;
    shorttics_turning = o->shorttics;

    vanilla_savegame_limit = o->vanilla_savegame_limit;
    vanilla_demo_limit = o->vanilla_demo_limit;

    M_SetMainMenuLayout(o->menu_layout);
    R_SetBlackBorders(o->black_borders);
    fix_intermission_delay = o->fix_intermission_delay;

    for (i = 0; i < MAXLOCALPLAYERS; i++)
    {
        R_SetPlayerSkin(i, o->skin[i]);
    }
    R_SetSkinDoomPalette(o->skin_doompal);

    split_layout_2p = o->split2p;
    split_layout_3p = o->split3p;
    split_layout_4p = o->split4p;
    split_layout_8p = o->split8p;
    spawn_with_shotgun = o->spawn_shotgun;
    keep_keys_on_death = o->keep_keys;
    keep_weapons_on_death = o->keep_weapons;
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

static boolean MenuActive(void)
{
    return menuactive;
}

static int LocalPlayers(void)
{
    return localplayers;
}

const lr_game_t lr_game_doom =
{
    "doom",
    "DOOM",
    false,

    &leveltime,
    deh_section_types,
    deh_signatures,

    D_DoomMain,
    D_RunFrame,
    M_LibretroRestart,

    D_LibretroEnterSetup,
    D_LibretroLeaveSetup,
    D_LibretroReloadConfig,
    G_LibretroDemoEnded,

    M_CrispyLRArmHook,

    M_CrispySetVideoMode,
    S_RestartSoundDevices,
    ApplyOptions,
    LR_CrispnessUpdate,
    GammaChanged,

    SkinWad_List,

    MenuActive,
    M_LibretroMenuAtTop,
    LocalPlayers,
    G_TurnTap,
    G_StickTurnTap,
    G_Turn180,
};
