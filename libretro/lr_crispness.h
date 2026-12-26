//
// AYCDoom - libretro port of Crispy Doom
//
// The settings of the games' Crispness menus, as core options: what the
// shared code (lr_crispness.c) and each game's table
// (lr_crispness_<game>.c) have in common. Both are built into each game.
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

#ifndef LR_CRISPNESS_H
#define LR_CRISPNESS_H

#include <stddef.h>

#include "crispy.h"

typedef struct
{
    const char *value;  // core option value
    int number;         // the game's value
} lr_choice_t;

#define LR_END_CHOICES { NULL, 0 }

// The values that more than one game uses.
extern const lr_choice_t lr_choices_off_on[];
extern const lr_choice_t lr_choices_widgets[];      // Never ... Status Bar
extern const lr_choice_t lr_choices_widgets3[];     // Never ... Always
extern const lr_choice_t lr_choices_widgets2[];     // Never, In Automap
extern const lr_choice_t lr_choices_brightmaps[];
extern const lr_choice_t lr_choices_sndchannels[];
extern const lr_choice_t lr_choices_bobfactor[];
extern const lr_choice_t lr_choices_centerweapon[];
extern const lr_choice_t lr_choices_secretmessage[];
extern const lr_choice_t lr_choices_freelook_hh[];  // Heretic, Hexen, Strife

typedef struct
{
    const char *key;
    const lr_choice_t *choices;
    size_t offset;      // of the variable in crispy_t, unless:
    int *variable;      // a variable of the game (NULL: in crispy_t)
    int effect;         // the game's: what else a change takes
} lr_crispness_option_t;

// The variable of an option, in crispy_t or of the game.
#define LR_CRISPY(field) offsetof(crispy_t, field), NULL
#define LR_GAMEVAR(var)  0, &(var)

// The game's (lr_crispness_<game>.c): its options, in the order of its
// Crispness menu...
extern const lr_crispness_option_t lr_crispness_options[];
extern const size_t lr_num_crispness_options;

// ...the values the game sets aside (returns the one to use instead)...
int LR_CrispnessRestrict(const lr_crispness_option_t *o, int value);

// ...and one option set while the game runs, with the side effects of its
// menu toggle (LR_CrispnessSetVariable() for the variable itself).
void LR_CrispnessChange(const lr_crispness_option_t *o, int value);

// lr_crispness.c
int *LR_CrispnessVariable(const lr_crispness_option_t *o);
void LR_CrispnessSetVariable(const lr_crispness_option_t *o, int value);

// Heretic, Hexen and Strife (lr_<game>.c): Smooth Diminishing Lighting,
// set after the current frame as the menu toggle does.
void LR_SetSmoothLighting(int smoothlight);

#endif
