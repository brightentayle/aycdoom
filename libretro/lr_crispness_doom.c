//
// AYCDoom - libretro port of Crispy Doom
//
// DOOM's Crispness menu, as core options (lr_crispness.c): its settings
// and the side effects of their menu toggles (src/doom/m_crispy.c).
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
#include "st_stuff.h"

#include "lr_crispness.h"
#include "lr_private.h"

extern void AM_LevelInit (boolean reinit);

static const lr_choice_t choices_demotimer[] =
{
    { "off", DEMOTIMER_OFF }, { "record", DEMOTIMER_RECORD },
    { "playback", DEMOTIMER_PLAYBACK }, { "both", DEMOTIMER_BOTH },
    LR_END_CHOICES
};

// The playback timer counts up (0) or down (1).
static const lr_choice_t choices_demotimerdir[] =
{
    { "forward", 0 }, { "backward", 1 }, LR_END_CHOICES
};

static const lr_choice_t choices_translucency[] =
{
    { "off", TRANSLUCENCY_OFF }, { "projectiles", TRANSLUCENCY_MISSILE },
    { "items", TRANSLUCENCY_ITEM }, { "both", TRANSLUCENCY_BOTH },
    LR_END_CHOICES
};

static const lr_choice_t choices_coloredblood[] =
{
    { "off", COLOREDBLOOD_OFF }, { "blood", COLOREDBLOOD_BLOOD },
    { "all", COLOREDBLOOD_ALL }, LR_END_CHOICES
};

static const lr_choice_t choices_freelook[] =
{
    { "off", FREELOOK_OFF }, { "spring", FREELOOK_SPRING },
    { "lock", FREELOOK_LOCK }, LR_END_CHOICES
};

static const lr_choice_t choices_freeaim[] =
{
    { "autoaim", FREEAIM_AUTO }, { "direct", FREEAIM_DIRECT },
    { "both", FREEAIM_BOTH }, LR_END_CHOICES
};

static const lr_choice_t choices_jump[] =
{
    { "off", JUMP_OFF }, { "low", JUMP_LOW }, { "high", JUMP_HIGH },
    LR_END_CHOICES
};

static const lr_choice_t choices_coloredhud[] =
{
    { "off", COLOREDHUD_OFF }, { "statusbar", COLOREDHUD_BAR },
    { "texts", COLOREDHUD_TEXT }, { "both", COLOREDHUD_BOTH },
    LR_END_CHOICES
};

static const lr_choice_t choices_crosshair[] =
{
    { "off", CROSSHAIR_OFF }, { "static", CROSSHAIR_STATIC },
    { "projected", CROSSHAIR_PROJECTED }, LR_END_CHOICES
};

// Index of the crosshair patch (r_things.c).
static const lr_choice_t choices_crosshairtype[] =
{
    { "cross", 0 }, { "chevron", 1 }, { "dot", 2 }, LR_END_CHOICES
};

static const lr_choice_t choices_statsformat[] =
{
    { "ratio", STATSFORMAT_RATIO }, { "remaining", STATSFORMAT_REMAINING },
    { "percent", STATSFORMAT_PERCENT }, { "boolean", STATSFORMAT_BOOLEAN },
    LR_END_CHOICES
};

// crispy->defaultskill counts from Hurt Me Plenty (M_SetDefaultDifficulty).
#define SKILL_INDEX(skill) (((skill) + NUM_SKILLS - SKILL_HMP) % NUM_SKILLS)

static const lr_choice_t choices_defaultskill[] =
{
    { "itytd", SKILL_INDEX(SKILL_ITYTD) }, { "hntr", SKILL_INDEX(SKILL_HNTR) },
    { "hmp", SKILL_INDEX(SKILL_HMP) }, { "uv", SKILL_INDEX(SKILL_UV) },
    { "nightmare", SKILL_INDEX(SKILL_NIGHTMARE) }, LR_END_CHOICES
};

// What else a change takes, besides setting the variable.
enum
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
};

// In the order of the Crispness menu.
const lr_crispness_option_t lr_crispness_options[] =
{
    // Visual
    { "aycdoom_coloredhud",      choices_coloredhud,   LR_CRISPY(coloredhud),     EFFECT_HUD },
    { "aycdoom_translucency",    choices_translucency, LR_CRISPY(translucency),   EFFECT_NONE },
    { "aycdoom_smoothlight",     lr_choices_off_on,    LR_CRISPY(smoothlight),    EFFECT_SMOOTHLIGHT },
    { "aycdoom_brightmaps",      lr_choices_brightmaps, LR_CRISPY(brightmaps),    EFFECT_NONE },
    { "aycdoom_coloredblood",    choices_coloredblood, LR_CRISPY(coloredblood),   EFFECT_BLOOD },
    { "aycdoom_flipcorpses",     lr_choices_off_on,    LR_CRISPY(flipcorpses),    EFFECT_CHEX_OFF },

    // Audible
    { "aycdoom_soundfull",       lr_choices_off_on,    LR_CRISPY(soundfull),      EFFECT_SOUNDFULL },
    { "aycdoom_soundfix",        lr_choices_off_on,    LR_CRISPY(soundfix),       EFFECT_NONE },
    { "aycdoom_sndchannels",     lr_choices_sndchannels, LR_GAMEVAR(snd_channels), EFFECT_SNDCHANNELS },
    { "aycdoom_soundmono",       lr_choices_off_on,    LR_CRISPY(soundmono),      EFFECT_SOUNDMONO },

    // Navigational
    { "aycdoom_extautomap",      lr_choices_off_on,    LR_CRISPY(extautomap),     EFFECT_NONE },
    { "aycdoom_smoothmap",       lr_choices_off_on,    LR_CRISPY(smoothmap),      EFFECT_SMOOTHMAP },
    { "aycdoom_automapstats",    lr_choices_widgets,   LR_CRISPY(automapstats),   EFFECT_NONE },
    { "aycdoom_statsformat",     choices_statsformat,  LR_CRISPY(statsformat),    EFFECT_NONE },
    { "aycdoom_leveltime",       lr_choices_widgets3,  LR_CRISPY(leveltime),      EFFECT_NONE },
    { "aycdoom_playercoords",    lr_choices_widgets2,  LR_CRISPY(playercoords),   EFFECT_NONE },
    { "aycdoom_secretmessage",   lr_choices_secretmessage, LR_CRISPY(secretmessage), EFFECT_NONE },

    // Tactical
    { "aycdoom_freelook",        choices_freelook,     LR_CRISPY(freelook),       EFFECT_LOOK },
    { "aycdoom_mouselook",       lr_choices_off_on,    LR_CRISPY(mouselook),      EFFECT_LOOK },
    { "aycdoom_bobfactor",       lr_choices_bobfactor, LR_CRISPY(bobfactor),      EFFECT_NONE },
    { "aycdoom_centerweapon",    lr_choices_centerweapon, LR_CRISPY(centerweapon), EFFECT_NONE },
    { "aycdoom_pitch",           lr_choices_off_on,    LR_CRISPY(pitch),          EFFECT_LOOK },
    { "aycdoom_neghealth",       lr_choices_off_on,    LR_CRISPY(neghealth),      EFFECT_HUD },
    { "aycdoom_defaultskill",    choices_defaultskill, LR_CRISPY(defaultskill),   EFFECT_DEFAULTSKILL },

    // Crosshair
    { "aycdoom_crosshair",       choices_crosshair,    LR_CRISPY(crosshair),      EFFECT_NONE },
    { "aycdoom_crosshairtype",   choices_crosshairtype, LR_CRISPY(crosshairtype), EFFECT_NONE },
    { "aycdoom_crosshairhealth", lr_choices_off_on,    LR_CRISPY(crosshairhealth), EFFECT_NONE },
    { "aycdoom_crosshairtarget", lr_choices_off_on,    LR_CRISPY(crosshairtarget), EFFECT_NONE },

    // Physical: these only act in single player games, where the
    // "critical" struct points at the crispy one (crispy.c).
    { "aycdoom_freeaim",         choices_freeaim,      LR_CRISPY(freeaim),        EFFECT_NONE },
    { "aycdoom_jump",            choices_jump,         LR_CRISPY(jump),           EFFECT_NONE },
    { "aycdoom_overunder",       lr_choices_off_on,    LR_CRISPY(overunder),      EFFECT_NONE },
    { "aycdoom_selfdamage",      lr_choices_off_on,    LR_CRISPY(selfdamage),     EFFECT_NONE },

    // Demos
    { "aycdoom_demotimer",       choices_demotimer,    LR_CRISPY(demotimer),      EFFECT_NONE },
    { "aycdoom_demotimerdir",    choices_demotimerdir, LR_CRISPY(demotimerdir),   EFFECT_NONE },
    { "aycdoom_demobar",         lr_choices_off_on,    LR_CRISPY(demobar),        EFFECT_NONE },
    { "aycdoom_btusetimer",      lr_choices_off_on,    LR_CRISPY(btusetimer),     EFFECT_NONE },
};

const size_t lr_num_crispness_options = arrlen(lr_crispness_options);

// Doom things that set a value of the option aside.
int LR_CrispnessRestrict(const lr_crispness_option_t *o, int value)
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
void LR_CrispnessChange(const lr_crispness_option_t *o, int value)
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

    LR_CrispnessSetVariable(o, value);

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
