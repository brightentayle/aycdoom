//
// AYCDoom - libretro port of Crispy Doom
//
// The settings of Crispy Doom's Crispness menu, as core options.
//
// The core leaves the Crispness menu out: its settings are core options
// (libretro_core_options.h). They take precedence over the configuration
// file, which still stores them. At startup they are only set; when one
// changes while the game runs, it is set with the side effects of its
// menu toggle (src/doom/m_crispy.c). The rendering ones (smooth lighting,
// looking up and down) wait for the end of the current frame there.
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
#include <string.h>

#include "crispy.h"
#include "doomstat.h"
#include "m_menu.h"
#include "p_local.h"
#include "s_sound.h"
#include "st_stuff.h"

#include "lr_private.h"

extern void AM_LevelInit (boolean reinit);

typedef struct
{
    const char *value;  // core option value
    int number;         // Crispy Doom's value
} choice_t;

#define END_CHOICES { NULL, 0 }

static const choice_t choices_off_on[] =
{
    { "disabled", 0 }, { "enabled", 1 }, END_CHOICES
};

static const choice_t choices_widgets[] =
{
    { "off", WIDGETS_OFF }, { "automap", WIDGETS_AUTOMAP },
    { "always", WIDGETS_ALWAYS }, { "statusbar", WIDGETS_STBAR },
    END_CHOICES
};

static const choice_t choices_demotimer[] =
{
    { "off", DEMOTIMER_OFF }, { "record", DEMOTIMER_RECORD },
    { "playback", DEMOTIMER_PLAYBACK }, { "both", DEMOTIMER_BOTH },
    END_CHOICES
};

// The playback timer counts up (0) or down (1).
static const choice_t choices_demotimerdir[] =
{
    { "forward", 0 }, { "backward", 1 }, END_CHOICES
};

static const choice_t choices_translucency[] =
{
    { "off", TRANSLUCENCY_OFF }, { "projectiles", TRANSLUCENCY_MISSILE },
    { "items", TRANSLUCENCY_ITEM }, { "both", TRANSLUCENCY_BOTH },
    END_CHOICES
};

static const choice_t choices_brightmaps[] =
{
    { "off", BRIGHTMAPS_OFF }, { "walls", BRIGHTMAPS_TEXTURES },
    { "items", BRIGHTMAPS_SPRITES }, { "both", BRIGHTMAPS_BOTH },
    END_CHOICES
};

static const choice_t choices_coloredblood[] =
{
    { "off", COLOREDBLOOD_OFF }, { "blood", COLOREDBLOOD_BLOOD },
    { "all", COLOREDBLOOD_ALL }, END_CHOICES
};

static const choice_t choices_sndchannels[] =
{
    { "8", 8 }, { "16", 16 }, { "32", 32 }, END_CHOICES
};

static const choice_t choices_freelook[] =
{
    { "off", FREELOOK_OFF }, { "spring", FREELOOK_SPRING },
    { "lock", FREELOOK_LOCK }, END_CHOICES
};

static const choice_t choices_bobfactor[] =
{
    { "full", BOBFACTOR_FULL }, { "75", BOBFACTOR_75 },
    { "off", BOBFACTOR_OFF }, END_CHOICES
};

static const choice_t choices_centerweapon[] =
{
    { "off", CENTERWEAPON_OFF }, { "centered", CENTERWEAPON_CENTER },
    { "bobbing", CENTERWEAPON_BOB }, END_CHOICES
};

static const choice_t choices_freeaim[] =
{
    { "autoaim", FREEAIM_AUTO }, { "direct", FREEAIM_DIRECT },
    { "both", FREEAIM_BOTH }, END_CHOICES
};

static const choice_t choices_jump[] =
{
    { "off", JUMP_OFF }, { "low", JUMP_LOW }, { "high", JUMP_HIGH },
    END_CHOICES
};

static const choice_t choices_coloredhud[] =
{
    { "off", COLOREDHUD_OFF }, { "statusbar", COLOREDHUD_BAR },
    { "texts", COLOREDHUD_TEXT }, { "both", COLOREDHUD_BOTH },
    END_CHOICES
};

static const choice_t choices_crosshair[] =
{
    { "off", CROSSHAIR_OFF }, { "static", CROSSHAIR_STATIC },
    { "projected", CROSSHAIR_PROJECTED }, END_CHOICES
};

// Index of the crosshair patch (r_things.c).
static const choice_t choices_crosshairtype[] =
{
    { "cross", 0 }, { "chevron", 1 }, { "dot", 2 }, END_CHOICES
};

static const choice_t choices_statsformat[] =
{
    { "ratio", STATSFORMAT_RATIO }, { "remaining", STATSFORMAT_REMAINING },
    { "percent", STATSFORMAT_PERCENT }, { "boolean", STATSFORMAT_BOOLEAN },
    END_CHOICES
};

static const choice_t choices_secretmessage[] =
{
    { "off", SECRETMESSAGE_OFF }, { "on", SECRETMESSAGE_ON },
    { "count", SECRETMESSAGE_COUNT }, END_CHOICES
};

// crispy->defaultskill counts from Hurt Me Plenty (M_SetDefaultDifficulty).
#define SKILL_INDEX(skill) (((skill) + NUM_SKILLS - SKILL_HMP) % NUM_SKILLS)

static const choice_t choices_defaultskill[] =
{
    { "itytd", SKILL_INDEX(SKILL_ITYTD) }, { "hntr", SKILL_INDEX(SKILL_HNTR) },
    { "hmp", SKILL_INDEX(SKILL_HMP) }, { "uv", SKILL_INDEX(SKILL_UV) },
    { "nightmare", SKILL_INDEX(SKILL_NIGHTMARE) }, END_CHOICES
};

// What else a change takes, besides setting the variable.
typedef enum
{
    EFFECT_NONE,
    EFFECT_HUD,          // redraw the status bar
    EFFECT_SMOOTHLIGHT,  // light tables, after the frame
    EFFECT_LOOK,         // recenter view and sky, after the frame
    EFFECT_BLOOD,        // Lost Souls bleed or not; off in Chex Quest
    EFFECT_CHEX_OFF,     // off in Chex Quest
    EFFECT_SOUNDFULL,    // weapon sound sources of the players
    EFFECT_SNDCHANNELS,  // reallocate the sound channels
    EFFECT_SOUNDMONO,    // stereo separation
    EFFECT_SMOOTHMAP,    // automap line drawing function
    EFFECT_DEFAULTSKILL, // New Game menu selection
} effect_t;

typedef struct
{
    const char *key;
    const choice_t *choices;
    size_t offset;       // of the variable in crispy_t
    effect_t effect;
} crispness_option_t;

#define CRISPY(field) offsetof(crispy_t, field)

// In the order of the Crispness menu.
static const crispness_option_t crispness_options[] =
{
    // Visual
    { "aycdoom_coloredhud",      choices_coloredhud,   CRISPY(coloredhud),     EFFECT_HUD },
    { "aycdoom_translucency",    choices_translucency, CRISPY(translucency),   EFFECT_NONE },
    { "aycdoom_smoothlight",     choices_off_on,       CRISPY(smoothlight),    EFFECT_SMOOTHLIGHT },
    { "aycdoom_brightmaps",      choices_brightmaps,   CRISPY(brightmaps),     EFFECT_NONE },
    { "aycdoom_coloredblood",    choices_coloredblood, CRISPY(coloredblood),   EFFECT_BLOOD },
    { "aycdoom_flipcorpses",     choices_off_on,       CRISPY(flipcorpses),    EFFECT_CHEX_OFF },

    // Audible (snd_channels is not in crispy_t)
    { "aycdoom_soundfull",       choices_off_on,       CRISPY(soundfull),      EFFECT_SOUNDFULL },
    { "aycdoom_soundfix",        choices_off_on,       CRISPY(soundfix),       EFFECT_NONE },
    { "aycdoom_sndchannels",     choices_sndchannels,  0,                      EFFECT_SNDCHANNELS },
    { "aycdoom_soundmono",       choices_off_on,       CRISPY(soundmono),      EFFECT_SOUNDMONO },

    // Navigational
    { "aycdoom_extautomap",      choices_off_on,       CRISPY(extautomap),     EFFECT_NONE },
    { "aycdoom_smoothmap",       choices_off_on,       CRISPY(smoothmap),      EFFECT_SMOOTHMAP },
    { "aycdoom_automapstats",    choices_widgets,      CRISPY(automapstats),   EFFECT_NONE },
    { "aycdoom_statsformat",     choices_statsformat,  CRISPY(statsformat),    EFFECT_NONE },
    { "aycdoom_leveltime",       choices_widgets,      CRISPY(leveltime),      EFFECT_NONE },
    { "aycdoom_playercoords",    choices_widgets,      CRISPY(playercoords),   EFFECT_NONE },
    { "aycdoom_secretmessage",   choices_secretmessage, CRISPY(secretmessage), EFFECT_NONE },

    // Tactical
    { "aycdoom_freelook",        choices_freelook,     CRISPY(freelook),       EFFECT_LOOK },
    { "aycdoom_mouselook",       choices_off_on,       CRISPY(mouselook),      EFFECT_LOOK },
    { "aycdoom_bobfactor",       choices_bobfactor,    CRISPY(bobfactor),      EFFECT_NONE },
    { "aycdoom_centerweapon",    choices_centerweapon, CRISPY(centerweapon),   EFFECT_NONE },
    { "aycdoom_pitch",           choices_off_on,       CRISPY(pitch),          EFFECT_LOOK },
    { "aycdoom_neghealth",       choices_off_on,       CRISPY(neghealth),      EFFECT_HUD },
    { "aycdoom_defaultskill",    choices_defaultskill, CRISPY(defaultskill),   EFFECT_DEFAULTSKILL },

    // Crosshair
    { "aycdoom_crosshair",       choices_crosshair,    CRISPY(crosshair),      EFFECT_NONE },
    { "aycdoom_crosshairtype",   choices_crosshairtype, CRISPY(crosshairtype), EFFECT_NONE },
    { "aycdoom_crosshairhealth", choices_off_on,       CRISPY(crosshairhealth), EFFECT_NONE },
    { "aycdoom_crosshairtarget", choices_off_on,       CRISPY(crosshairtarget), EFFECT_NONE },

    // Physical: these only act in single player games, where the
    // "critical" struct points at the crispy one (crispy.c).
    { "aycdoom_freeaim",         choices_freeaim,      CRISPY(freeaim),        EFFECT_NONE },
    { "aycdoom_jump",            choices_jump,         CRISPY(jump),           EFFECT_NONE },
    { "aycdoom_overunder",       choices_off_on,       CRISPY(overunder),      EFFECT_NONE },
    { "aycdoom_selfdamage",      choices_off_on,       CRISPY(selfdamage),     EFFECT_NONE },

    // Demos
    { "aycdoom_demotimer",       choices_demotimer,    CRISPY(demotimer),      EFFECT_NONE },
    { "aycdoom_demotimerdir",    choices_demotimerdir, CRISPY(demotimerdir),   EFFECT_NONE },
    { "aycdoom_demobar",         choices_off_on,       CRISPY(demobar),        EFFECT_NONE },
    { "aycdoom_btusetimer",      choices_off_on,       CRISPY(btusetimer),     EFFECT_NONE },
};

#define NUM_CRISPNESS_OPTIONS arrlen(crispness_options)

// The values last read from the core options.
static int option_values[NUM_CRISPNESS_OPTIONS];

static int *Variable(const crispness_option_t *o)
{
    return (int *) ((char *) crispy + o->offset);
}

static boolean FindChoice(const choice_t *choices, const char *value,
                          int *number)
{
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

static int ReadOption(const crispness_option_t *o)
{
    int number;

    if (FindChoice(o->choices, LR_CoreOptionValue(o->key), &number)
     || FindChoice(o->choices, LR_CoreOptionDefault(o->key), &number))
    {
        return number;
    }

    return o->choices[0].number;
}

// Doom things that set a value of the option aside.
static int Restrict(const crispness_option_t *o, int value)
{
    // The Crispness menu does not offer these in Chex Quest.
    if ((o->effect == EFFECT_BLOOD || o->effect == EFFECT_CHEX_OFF)
     && gameversion == exe_chex)
    {
        return 0;
    }

    return value;
}

// [crispy] switch the NOBLOOD flag of the Lost Souls (m_crispy.c)
static void UpdateLostSouls(void)
{
    thinker_t *th;

    for (th = thinkercap.next; th && th != &thinkercap; th = th->next)
    {
        if (th->function.acp1 == (actionf_p1) P_MobjThinker)
        {
            mobj_t *mobj = (mobj_t *) th;

            if (mobj->type == MT_SKULL)
            {
                if (crispy->coloredblood == COLOREDBLOOD_ALL)
                {
                    mobj->flags |= MF_NOBLOOD;
                }
                else
                {
                    mobj->flags &= ~MF_NOBLOOD;
                }
            }
        }
    }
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

// Sets one option while the game runs.
static void ChangeOption(const crispness_option_t *o, int value)
{
    int i;

    switch (o->effect)
    {
        case EFFECT_SNDCHANNELS:
            SetSoundChannels(value);
            return;

        case EFFECT_SMOOTHLIGHT:
            // The renderer uses it: set after the frame.
            M_CrispySetSmoothLighting(value);
            return;

        default:
            break;
    }

    *Variable(o) = value;

    switch (o->effect)
    {
        case EFFECT_HUD:
            ST_Refresh();
            break;

        case EFFECT_LOOK:
            M_CrispyResetLook();
            break;

        case EFFECT_BLOOD:
            UpdateLostSouls();
            break;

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

        case EFFECT_DEFAULTSKILL:
            M_SetDefaultDifficulty();
            break;

        default:
            break;
    }
}

// Called by D_DoomMain() once the game version is known, before the
// renderer, the menus and the sound are set up (they pick the values up).
void LR_CrispnessStartup(void)
{
    size_t i;

    for (i = 0; i < NUM_CRISPNESS_OPTIONS; ++i)
    {
        const crispness_option_t *o = &crispness_options[i];
        const int value = Restrict(o, ReadOption(o));

        option_values[i] = value;

        if (o->effect == EFFECT_SNDCHANNELS)
        {
            snd_channels = value;
        }
        else
        {
            *Variable(o) = value;
        }
    }
}

// The values the core options set, back in their variables (the
// configuration file was read again after setup ran).
void LR_CrispnessReapply(void)
{
    size_t i;

    for (i = 0; i < NUM_CRISPNESS_OPTIONS; ++i)
    {
        const crispness_option_t *o = &crispness_options[i];

        if (o->effect == EFFECT_SNDCHANNELS)
        {
            snd_channels = option_values[i];
        }
        else
        {
            *Variable(o) = option_values[i];
        }
    }
}

// Called when the core options changed while the game runs.
void LR_CrispnessUpdate(void)
{
    size_t i;

    for (i = 0; i < NUM_CRISPNESS_OPTIONS; ++i)
    {
        const crispness_option_t *o = &crispness_options[i];
        const int value = Restrict(o, ReadOption(o));

        if (value != option_values[i])
        {
            option_values[i] = value;
            ChangeOption(o, value);
        }
    }
}
