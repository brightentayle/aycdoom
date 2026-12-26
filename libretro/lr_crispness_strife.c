//
// AYCDoom - libretro port of Crispy Doom
//
// Strife's Crispness menu, as core options (lr_crispness.c): its
// settings and the side effects of their menu toggles
// (src/strife/m_crispy.c). Its Run Centering item is the Input > Run
// Centers View core option, which libretro.c applies in every game that
// has it.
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

#include <stddef.h>

#include "crispy.h"
#include "doomstat.h"
#include "m_menu.h"
#include "p_local.h"
#include "s_sound.h"

#include "lr_crispness.h"
#include "lr_private.h"
#include "lr_split.h"

extern void AM_LevelInit (boolean reinit);

// Strife draws some things translucent itself: the Crispness menu adds
// only the projectiles.
static const lr_choice_t choices_translucency[] =
{
    { "off", TRANSLUCENCY_OFF }, { "projectiles", TRANSLUCENCY_MISSILE },
    LR_END_CHOICES
};

// crispy->defaultskill counts from the second skill, Rookie (d_main.c,
// M_SetDefaultDifficulty()).
#define SKILL_INDEX(skill) (((skill) + NUM_SKILLS - SKILL_HNTR) % NUM_SKILLS)

static const lr_choice_t choices_defaultskill[] =
{
    { "training", SKILL_INDEX(SKILL_ITYTD) },
    { "rookie", SKILL_INDEX(SKILL_HNTR) },
    { "veteran", SKILL_INDEX(SKILL_HMP) },
    { "elite", SKILL_INDEX(SKILL_UV) },
    { "bloodbath", SKILL_INDEX(SKILL_NIGHTMARE) },
    LR_END_CHOICES
};

enum
{
    EFFECT_NONE,
    EFFECT_SMOOTHLIGHT,  // light tables, after the frame
    EFFECT_SOUNDFULL,    // weapon sound sources of the players
    EFFECT_SNDCHANNELS,  // reallocate the sound channels
    EFFECT_SOUNDMONO,    // stereo separation
    EFFECT_SMOOTHMAP,    // automap line drawing function
    EFFECT_MOUSELOOK,    // the "critical" struct
    EFFECT_DEFAULTSKILL, // New Game menu selection
};

// In the order of the Crispness menu.
const lr_crispness_option_t lr_crispness_options[] =
{
    // Visual
    { "aycdoom_smoothlight",          lr_choices_off_on,       LR_CRISPY(smoothlight),     EFFECT_SMOOTHLIGHT },
    { "aycdoom_translucency_strife",  choices_translucency,    LR_CRISPY(translucency),    EFFECT_NONE },

    // Audible
    { "aycdoom_soundfull",            lr_choices_off_on,       LR_CRISPY(soundfull),       EFFECT_SOUNDFULL },
    { "aycdoom_soundfix",             lr_choices_off_on,       LR_CRISPY(soundfix),        EFFECT_NONE },
    { "aycdoom_sndchannels",          lr_choices_sndchannels,  LR_GAMEVAR(snd_channels),   EFFECT_SNDCHANNELS },
    { "aycdoom_soundmono",            lr_choices_off_on,       LR_CRISPY(soundmono),       EFFECT_SOUNDMONO },

    // Navigational
    { "aycdoom_smoothmap",            lr_choices_off_on,       LR_CRISPY(smoothmap),       EFFECT_SMOOTHMAP },
    { "aycdoom_leveltime",            lr_choices_widgets3,     LR_CRISPY(leveltime),       EFFECT_NONE },
    { "aycdoom_playercoords",         lr_choices_widgets2,     LR_CRISPY(playercoords),    EFFECT_NONE },

    // Tactical
    { "aycdoom_freelook_hh",          lr_choices_freelook_hh,  LR_CRISPY(freelook_hh),     EFFECT_NONE },
    { "aycdoom_mouselook",            lr_choices_off_on,       LR_CRISPY(mouselook),       EFFECT_MOUSELOOK },
    { "aycdoom_bobfactor",            lr_choices_bobfactor,    LR_CRISPY(bobfactor),       EFFECT_NONE },
    { "aycdoom_centerweapon",         lr_choices_centerweapon, LR_CRISPY(centerweapon),    EFFECT_NONE },
    { "aycdoom_defaultskill_strife",  choices_defaultskill,    LR_CRISPY(defaultskill),    EFFECT_DEFAULTSKILL },

    // Crosshair
    { "aycdoom_crosshair_strife",     lr_choices_off_on,       LR_CRISPY(crosshair),       EFFECT_NONE },
    { "aycdoom_crosshairhealth",      lr_choices_off_on,       LR_CRISPY(crosshairhealth), EFFECT_NONE },
};

const size_t lr_num_crispness_options = arrlen(lr_crispness_options);

int LR_CrispnessRestrict(const lr_crispness_option_t *o, int value)
{
    return value;
}

static void SetSoundChannels(int channels)
{
    int i;

    // S_UpdateSndChannels() steps through 8, 16 and 32, stopping the
    // sounds that play and reallocating the channels.
    for (i = 0; i < 3 && snd_channels != channels; ++i)
    {
        S_UpdateSndChannels(1);
    }
}

void LR_CrispnessChange(const lr_crispness_option_t *o, int value)
{
    int i;

    switch (o->effect)
    {
        case EFFECT_SMOOTHLIGHT:
            // The renderer uses it: set after the frame.
            LR_SetSmoothLighting(value);
            return;

        case EFFECT_SNDCHANNELS:
            SetSoundChannels(value);
            return;

        default:
            break;
    }

    LR_CrispnessSetVariable(o, value);

    switch (o->effect)
    {
        case EFFECT_SOUNDFULL:
            // [crispy] weapon sound sources
            for (i = 0; i < MAXPLAYERS; i++)
            {
                if (playeringame[i])
                {
                    players[i].so = Crispy_PlayerSO(i);
                }
            }
            break;

        case EFFECT_SOUNDMONO:
            S_UpdateStereoSeparation();
            break;

        case EFFECT_SMOOTHMAP:
            // [crispy] update the function pointer used to draw lines
            AM_LevelInit(true);
            break;

        case EFFECT_MOUSELOOK:
            // [crispy] update the "critical" struct (a local multiplayer
            // game has no network to keep in sync)
            CheckCrispySingleplayer(!demorecording && !demoplayback
                                    && (!netgame || LOCALGAME));
            break;

        case EFFECT_DEFAULTSKILL:
            M_SetDefaultDifficulty();
            break;

        default:
            break;
    }
}
