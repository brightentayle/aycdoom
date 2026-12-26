//
// AYCDoom - libretro port of Crispy Doom
//
// The settings of the games' Crispness menus, as core options.
//
// The core leaves the Crispness menus out: their settings are core
// options (libretro_core_options.h), in the game's table
// (lr_crispness_<game>.c). They take precedence over the configuration
// file, which still stores them. At startup they are only set; when one
// changes while the game runs, it is set with the side effects of its
// menu toggle. The rendering ones (smooth lighting, DOOM's looking up and
// down) wait for the end of the current frame there. This file is built
// into each game, with the game's headers.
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
#include <string.h>

#include "crispy.h"

#include "lr_crispness.h"
#include "lr_private.h"

const lr_choice_t lr_choices_off_on[] =
{
    { "disabled", 0 }, { "enabled", 1 }, LR_END_CHOICES
};

const lr_choice_t lr_choices_widgets[] =
{
    { "off", WIDGETS_OFF }, { "automap", WIDGETS_AUTOMAP },
    { "always", WIDGETS_ALWAYS }, { "statusbar", WIDGETS_STBAR },
    LR_END_CHOICES
};

const lr_choice_t lr_choices_widgets3[] =
{
    { "off", WIDGETS_OFF }, { "automap", WIDGETS_AUTOMAP },
    { "always", WIDGETS_ALWAYS }, LR_END_CHOICES
};

const lr_choice_t lr_choices_widgets2[] =
{
    { "off", WIDGETS_OFF }, { "automap", WIDGETS_AUTOMAP }, LR_END_CHOICES
};

const lr_choice_t lr_choices_brightmaps[] =
{
    { "off", BRIGHTMAPS_OFF }, { "walls", BRIGHTMAPS_TEXTURES },
    { "items", BRIGHTMAPS_SPRITES }, { "both", BRIGHTMAPS_BOTH },
    LR_END_CHOICES
};

const lr_choice_t lr_choices_sndchannels[] =
{
    { "8", 8 }, { "16", 16 }, { "32", 32 }, LR_END_CHOICES
};

const lr_choice_t lr_choices_bobfactor[] =
{
    { "full", BOBFACTOR_FULL }, { "75", BOBFACTOR_75 },
    { "off", BOBFACTOR_OFF }, LR_END_CHOICES
};

const lr_choice_t lr_choices_centerweapon[] =
{
    { "off", CENTERWEAPON_OFF }, { "centered", CENTERWEAPON_CENTER },
    { "bobbing", CENTERWEAPON_BOB }, LR_END_CHOICES
};

const lr_choice_t lr_choices_secretmessage[] =
{
    { "off", SECRETMESSAGE_OFF }, { "on", SECRETMESSAGE_ON },
    { "count", SECRETMESSAGE_COUNT }, LR_END_CHOICES
};

const lr_choice_t lr_choices_freelook_hh[] =
{
    { "lock", FREELOOK_HH_LOCK }, { "spring", FREELOOK_HH_SPRING },
    LR_END_CHOICES
};

// The values last read from the core options.
static int *option_values;

int *LR_CrispnessVariable(const lr_crispness_option_t *o)
{
    if (o->variable != NULL)
    {
        return o->variable;
    }

    return (int *) ((char *) crispy + o->offset);
}

void LR_CrispnessSetVariable(const lr_crispness_option_t *o, int value)
{
    *LR_CrispnessVariable(o) = value;
}

static boolean FindChoice(const lr_choice_t *choices, const char *value,
                          int *number)
{
    if (value == NULL)
    {
        return false;
    }

    for (; choices->value != NULL; ++choices)
    {
        if (!strcmp(choices->value, value))
        {
            *number = choices->number;
            return true;
        }
    }

    return false;
}

static int ReadOption(const lr_crispness_option_t *o)
{
    int number;

    if (FindChoice(o->choices, LR_CoreOptionValue(o->key), &number)
     || FindChoice(o->choices, LR_CoreOptionDefault(o->key), &number))
    {
        return number;
    }

    return o->choices[0].number;
}

// Called by the game's main function once the configuration file was
// read (DOOM: once the game version is known), before the renderer, the
// menus and the sound are set up (they pick the values up).
void LR_CrispnessStartup(void)
{
    size_t i;

    if (option_values == NULL)
    {
        option_values = calloc(lr_num_crispness_options,
                               sizeof(*option_values));
    }

    for (i = 0; i < lr_num_crispness_options; ++i)
    {
        const lr_crispness_option_t *o = &lr_crispness_options[i];
        const int value = LR_CrispnessRestrict(o, ReadOption(o));

        option_values[i] = value;
        LR_CrispnessSetVariable(o, value);
    }
}

// The values the core options set, back in their variables (the
// configuration file was read again after setup ran).
void LR_CrispnessReapply(void)
{
    size_t i;

    if (option_values == NULL)
    {
        return;
    }

    for (i = 0; i < lr_num_crispness_options; ++i)
    {
        LR_CrispnessSetVariable(&lr_crispness_options[i], option_values[i]);
    }
}

// Called when the core options changed while the game runs.
void LR_CrispnessUpdate(void)
{
    size_t i;

    if (option_values == NULL)
    {
        return;
    }

    for (i = 0; i < lr_num_crispness_options; ++i)
    {
        const lr_crispness_option_t *o = &lr_crispness_options[i];
        const int value = LR_CrispnessRestrict(o, ReadOption(o));

        if (value != option_values[i])
        {
            option_values[i] = value;
            LR_CrispnessChange(o, value);
        }
    }
}
