//
// AYCDoom - libretro port of Crispy Doom
//
// Heretic's Crispness menu, as core options (lr_crispness.c): its
// settings and the side effects of their menu toggles
// (src/heretic/mn_menu.c).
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
#include "doomdef.h"
#include "s_sound.h"

#include "lr_crispness.h"
#include "lr_private.h"

// mn_menu.c: the Skill menu starts on the default difficulty.
extern void MN_LibretroSetDefaultSkill(void);

// The "items" of DOOM are the weapon flashes.
static const lr_choice_t choices_translucency[] =
{
    { "off", TRANSLUCENCY_OFF }, { "projectiles", TRANSLUCENCY_MISSILE },
    { "flashes", TRANSLUCENCY_ITEM }, { "both", TRANSLUCENCY_BOTH },
    LR_END_CHOICES
};

static const lr_choice_t choices_crosshair[] =
{
    { "off", CROSSHAIR_HE_OFF }, { "opaque", CROSSHAIR_HE_OPAQUE },
    { "translucent", CROSSHAIR_HE_TRANSLUCENT }, LR_END_CHOICES
};

static const lr_choice_t choices_crosshairtype[] =
{
    { "dot", CROSSHAIRTYPE_HE_DOT }, { "cross1", CROSSHAIRTYPE_HE_CROSS1 },
    { "cross2", CROSSHAIRTYPE_HE_CROSS2 }, LR_END_CHOICES
};

static const lr_choice_t choices_crosshaircolor[] =
{
    { "gold", CROSSHAIRCOLOR_HE_GOLD }, { "white", CROSSHAIRCOLOR_HE_WHITE },
    { "green", CROSSHAIRCOLOR_HE_FSHUD }, LR_END_CHOICES
};

// crispy->defaultskill counts from the third skill, Bringest Them Oneth
// (d_main.c, mn_menu.c).
#define SKILL_INDEX(skill) (((skill) + NUM_SKILLS - SKILL_HMP) % NUM_SKILLS)

static const lr_choice_t choices_defaultskill[] =
{
    { "wetnurse", SKILL_INDEX(SKILL_ITYTD) },
    { "yellowbellies", SKILL_INDEX(SKILL_HNTR) },
    { "bringest", SKILL_INDEX(SKILL_HMP) },
    { "smitemeister", SKILL_INDEX(SKILL_UV) },
    { "blackplague", SKILL_INDEX(SKILL_NIGHTMARE) },
    LR_END_CHOICES
};

enum
{
    EFFECT_NONE,
    EFFECT_SMOOTHLIGHT,  // light tables, after the frame
    EFFECT_SNDCHANNELS,  // reallocate the sound channels
    EFFECT_DEFAULTSKILL, // Skill menu selection
};

// In the order of the Crispness menu.
const lr_crispness_option_t lr_crispness_options[] =
{
    // Visual
    { "aycdoom_brightmaps",            lr_choices_brightmaps,   LR_CRISPY(brightmaps),      EFFECT_NONE },
    { "aycdoom_smoothlight",           lr_choices_off_on,       LR_CRISPY(smoothlight),     EFFECT_SMOOTHLIGHT },
    { "aycdoom_translucency_raven",    choices_translucency,    LR_CRISPY(translucency),    EFFECT_NONE },

    // Audible
    { "aycdoom_soundmono",             lr_choices_off_on,       LR_CRISPY(soundmono),       EFFECT_NONE },
    { "aycdoom_sndchannels",           lr_choices_sndchannels,  LR_GAMEVAR(snd_Channels),   EFFECT_SNDCHANNELS },
    { "aycdoom_lvlwpnsnd",             lr_choices_off_on,       LR_CRISPY(lvlwpnsnd),       EFFECT_NONE },

    // Navigational
    { "aycdoom_automapstats",          lr_choices_widgets,      LR_CRISPY(automapstats),    EFFECT_NONE },
    { "aycdoom_leveltime",             lr_choices_widgets3,     LR_CRISPY(leveltime),       EFFECT_NONE },
    { "aycdoom_playercoords",          lr_choices_widgets2,     LR_CRISPY(playercoords),    EFFECT_NONE },
    { "aycdoom_secretmessage",         lr_choices_secretmessage, LR_CRISPY(secretmessage),  EFFECT_NONE },

    // Tactical
    { "aycdoom_freelook_hh",           lr_choices_freelook_hh,  LR_CRISPY(freelook_hh),     EFFECT_NONE },
    { "aycdoom_mouselook",             lr_choices_off_on,       LR_CRISPY(mouselook),       EFFECT_NONE },
    { "aycdoom_bobfactor",             lr_choices_bobfactor,    LR_CRISPY(bobfactor),       EFFECT_NONE },
    { "aycdoom_centerweapon",          lr_choices_centerweapon, LR_CRISPY(centerweapon),    EFFECT_NONE },
    { "aycdoom_defaultskill_heretic",  choices_defaultskill,    LR_CRISPY(defaultskill),    EFFECT_DEFAULTSKILL },

    // Crosshair
    { "aycdoom_crosshair_raven",       choices_crosshair,       LR_CRISPY(crosshair),       EFFECT_NONE },
    { "aycdoom_crosshairtype_raven",   choices_crosshairtype,   LR_CRISPY(crosshairtype),   EFFECT_NONE },
    { "aycdoom_crosshaircolor_heretic", choices_crosshaircolor, LR_CRISPY(crosshaircolor),  EFFECT_NONE },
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
    for (i = 0; i < 3 && snd_Channels != channels; ++i)
    {
        S_UpdateSndChannels(1);
    }
}

void LR_CrispnessChange(const lr_crispness_option_t *o, int value)
{
    switch (o->effect)
    {
        case EFFECT_SMOOTHLIGHT:
            // The renderer uses it: set after the frame.
            LR_SetSmoothLighting(value);
            break;

        case EFFECT_SNDCHANNELS:
            SetSoundChannels(value);
            break;

        case EFFECT_DEFAULTSKILL:
            LR_CrispnessSetVariable(o, value);
            MN_LibretroSetDefaultSkill();
            break;

        default:
            LR_CrispnessSetVariable(o, value);
            break;
    }
}
