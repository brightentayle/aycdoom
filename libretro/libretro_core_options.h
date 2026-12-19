//
// AYCDoom - libretro port of Crispy Doom
//
// Core option definitions (RetroArch: Quick Menu > Core Options).
//
// These hold the baseline settings of crispy-doom-setup (video mode,
// sound devices, analog/mouse tuning, compatibility). Game controls are
// not here: the gamepad is rebound in Quick Menu > Controls, and the
// keyboard and mouse bindings are Crispy Doom's own, set in its setup
// program (General > Boot into Setup).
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

#ifndef AYCDOOM_LIBRETRO_CORE_OPTIONS_H
#define AYCDOOM_LIBRETRO_CORE_OPTIONS_H

#include <stdlib.h>
#include <string.h>

#include "libretro.h"

static struct retro_core_option_v2_category option_cats_us[] =
{
    {
        "general",
        "General",
        "What the core starts with."
    },
    {
        "video",
        "Video",
        "Rendering resolution, widescreen, aspect ratio and framerate."
    },
    {
        "audio",
        "Audio",
        "Sound effects device, music synthesizer and output sample rate."
    },
    {
        "input",
        "Input Settings",
        "Running, gamepad stick tuning and mouse acceleration. Game "
        "controls are bound in Quick Menu > Controls (gamepad) or in "
        "Setup (keyboard and mouse, see General > Boot into Setup)."
    },
    {
        "compat",
        "Compatibility",
        "Vanilla Doom engine limits."
    },
    { NULL, NULL, NULL },
};

#define OPT_ENABLED_DISABLED \
    { \
        { "enabled",  "Enabled" }, \
        { "disabled", "Disabled" }, \
        { NULL, NULL }, \
    }

#define OPT_DISABLED_ENABLED \
    { \
        { "disabled", "Disabled" }, \
        { "enabled",  "Enabled" }, \
        { NULL, NULL }, \
    }

// Plain ON/OFF toggles: RetroArch shows these labels as a switch.
#define OPT_OFF_ON \
    { \
        { "disabled", "OFF" }, \
        { "enabled",  "ON" }, \
        { NULL, NULL }, \
    }

#define OPT_SENSITIVITY \
    { \
        { "0", NULL }, { "1", NULL }, { "2", NULL }, { "3", NULL }, \
        { "4", NULL }, { "5", NULL }, { "6", NULL }, { "7", NULL }, \
        { "8", NULL }, { "9", NULL }, { "10", NULL }, { "11", NULL }, \
        { "12", NULL }, { "13", NULL }, { "14", NULL }, { "15", NULL }, \
        { "16", NULL }, { "17", NULL }, { "18", NULL }, { "19", NULL }, \
        { "20", NULL }, \
        { NULL, NULL }, \
    }

#define OPT_ACCELERATION \
    { \
        { "1.0", NULL }, { "1.5", NULL }, { "2.0", NULL }, { "2.5", NULL }, \
        { "3.0", NULL }, { "3.5", NULL }, { "4.0", NULL }, { "4.5", NULL }, \
        { "5.0", NULL }, \
        { NULL, NULL }, \
    }

#define OPT_THRESHOLD \
    { \
        { "0", NULL }, { "1", NULL }, { "2", NULL }, { "3", NULL }, \
        { "4", NULL }, { "5", NULL }, { "6", NULL }, { "7", NULL }, \
        { "8", NULL }, { "9", NULL }, { "10", NULL }, { "11", NULL }, \
        { "12", NULL }, { "13", NULL }, { "14", NULL }, { "15", NULL }, \
        { "16", NULL }, { "17", NULL }, { "18", NULL }, { "19", NULL }, \
        { "20", NULL }, { "21", NULL }, { "22", NULL }, { "23", NULL }, \
        { "24", NULL }, { "25", NULL }, { "26", NULL }, { "27", NULL }, \
        { "28", NULL }, { "29", NULL }, { "30", NULL }, { "31", NULL }, \
        { "32", NULL }, \
        { NULL, NULL }, \
    }

static struct retro_core_option_v2_definition option_defs_us[] =
{
    // -----------------------------------------------------------------
    // General
    // -----------------------------------------------------------------
    {
        "aycdoom_boot_setup",
        "General > Boot into Setup",
        "Boot into Setup",
        "ON starts with crispy-doom-setup, to set up the keyboard and "
        "mouse controls and the accessibility options; its \"Save "
        "parameters and launch DOOM\" button then starts the game. OFF "
        "starts the game directly. Takes effect when content is loaded.",
        NULL,
        "general",
        OPT_OFF_ON,
        "disabled"
    },

    // -----------------------------------------------------------------
    // Video
    // -----------------------------------------------------------------
    {
        "aycdoom_hires",
        "Video > Hi-Res Rendering",
        "Hi-Res Rendering",
        "Crispy Doom's high resolution rendering. OFF renders the "
        "original 320x200 picture, shown as 320x240 with aspect ratio "
        "correction. ON renders twice as many pixels each way: 640x400, "
        "shown as 640x480. Widescreen widens either one.",
        NULL,
        "video",
        OPT_OFF_ON,
        "enabled"
    },
    {
        "aycdoom_widescreen",
        "Video > Widescreen",
        "Widescreen",
        "Show more of the scene to the sides instead of a 4:3 picture. "
        "Needs Aspect Ratio Correction.",
        NULL,
        "video",
        {
            { "off",   "Off (4:3)" },
            { "16:10", NULL },
            { "16:9",  NULL },
            { "21:9",  NULL },
            { NULL, NULL },
        },
        "16:9"
    },
    {
        "aycdoom_aspect_correction",
        "Video > Aspect Ratio Correction",
        "Aspect Ratio Correction",
        "Stretch the picture vertically by 20% as on the original 4:3 "
        "displays. When disabled, pixels are square and widescreen is "
        "off.",
        NULL,
        "video",
        OPT_ENABLED_DISABLED,
        "enabled"
    },
    {
        "aycdoom_framerate",
        "Video > Framerate",
        "Framerate",
        "Frames per second shown. The game runs at 35 tics per second "
        "whatever the setting: higher rates show interpolated frames in "
        "between (Crispy Doom's uncapped framerate). Match your display's "
        "refresh rate for smooth motion; 35 fps shows the original, "
        "uninterpolated frames.",
        NULL,
        "video",
        {
            { "35",  "35 fps (original)" },
            { "60",  "60 fps" },
            { "70",  "70 fps" },
            { "72",  "72 fps" },
            { "75",  "75 fps" },
            { "90",  "90 fps" },
            { "100", "100 fps" },
            { "120", "120 fps" },
            { "144", "144 fps" },
            { "165", "165 fps" },
            { "240", "240 fps" },
            { NULL, NULL },
        },
        "60"
    },

    // -----------------------------------------------------------------
    // Audio
    // -----------------------------------------------------------------
    {
        "aycdoom_sfx",
        "Audio > Sound Effects",
        "Sound Effects",
        "Digital sound effects, the PC speaker beeps of the original, or "
        "no sound effects.",
        NULL,
        "audio",
        {
            { "digital",   "Digital" },
            { "pcspeaker", "PC Speaker" },
            { "disabled",  "Disabled" },
            { NULL, NULL },
        },
        "digital"
    },
    {
        "aycdoom_pitchshift",
        "Audio > Pitch-Shifted Sounds",
        "Pitch-Shifted Sounds",
        "Randomly vary the pitch of sound effects, like early versions "
        "of Doom.",
        NULL,
        "audio",
        OPT_DISABLED_ENABLED,
        "disabled"
    },
    {
        "aycdoom_music",
        "Audio > Music",
        "Music",
        "Music played through an emulated OPL FM synthesizer "
        "(Adlib/Sound Blaster). OPL3 is Crispy Doom's default.",
        NULL,
        "audio",
        {
            { "opl3",     "OPL3" },
            { "opl2",     "OPL2" },
            { "disabled", "Disabled" },
            { NULL, NULL },
        },
        "opl3"
    },
    {
        "aycdoom_samplerate",
        "Audio > Sample Rate",
        "Sample Rate",
        "Output sample rate of the sound mixer.",
        NULL,
        "audio",
        {
            { "11025", "11025 Hz" },
            { "22050", "22050 Hz" },
            { "32000", "32000 Hz" },
            { "44100", "44100 Hz" },
            { "48000", "48000 Hz" },
            { NULL, NULL },
        },
        "44100"
    },

    // -----------------------------------------------------------------
    // Input settings (bindings live in Quick Menu > Controls)
    // -----------------------------------------------------------------
    {
        "aycdoom_always_run",
        "Input > Always Run",
        "Always Run",
        "Run without holding the Run button. The Run button then walks. "
        "Can also be toggled in game with the Toggle Always Run button "
        "(Caps Lock on the keyboard).",
        NULL,
        "input",
        OPT_DISABLED_ENABLED,
        "disabled"
    },
    {
        "aycdoom_run_centers_view",
        "Input > Run Centers View",
        "Run Centers View",
        "Running recenters the view when free look is enabled.",
        NULL,
        "input",
        OPT_ENABLED_DISABLED,
        "enabled"
    },
    {
        "aycdoom_pad_deadzone",
        "Input > Gamepad Stick Dead Zone",
        "Gamepad Stick Dead Zone",
        "Part of the analog stick range around the center that is "
        "ignored.",
        NULL,
        "input",
        {
            { "0",  "0%" },
            { "5",  "5%" },
            { "10", "10%" },
            { "15", "15%" },
            { "20", "20%" },
            { "25", "25%" },
            { "30", "30%" },
            { NULL, NULL },
        },
        "15"
    },
    {
        "aycdoom_pad_move_speed",
        "Input > Gamepad Movement Sensitivity",
        "Gamepad Movement Sensitivity",
        "Movement speed of the left stick (10 is normal).",
        NULL,
        "input",
        OPT_SENSITIVITY,
        "10"
    },
    {
        "aycdoom_pad_turn_speed",
        "Input > Gamepad Turn Sensitivity",
        "Gamepad Turn Sensitivity",
        "Turning speed of the right stick (10 is normal).",
        NULL,
        "input",
        OPT_SENSITIVITY,
        "10"
    },
    {
        "aycdoom_pad_look_speed",
        "Input > Gamepad Look Sensitivity",
        "Gamepad Look Sensitivity",
        "Up/down look speed of the right stick (10 is normal). Looking "
        "needs Free Look enabled in the Crispness menu.",
        NULL,
        "input",
        OPT_SENSITIVITY,
        "10"
    },
    {
        "aycdoom_pad_invert_look",
        "Input > Gamepad Invert Look",
        "Gamepad Invert Look",
        "Invert the up/down look direction of the right stick.",
        NULL,
        "input",
        OPT_DISABLED_ENABLED,
        "disabled"
    },
    {
        "aycdoom_mouse_vertical",
        "Input > Vertical Mouse Movement",
        "Vertical Mouse Movement",
        "Moving the mouse forward and backward moves the player (when "
        "mouse look is off).",
        NULL,
        "input",
        OPT_DISABLED_ENABLED,
        "disabled"
    },
    {
        "aycdoom_mouse_dclick_use",
        "Input > Double Click Acts as Use",
        "Double Click Acts as Use",
        "Double clicking the forward or strafe mouse buttons (middle and "
        "right by default), or the Strafe button of the gamepad, opens "
        "doors and presses switches.",
        NULL,
        "input",
        OPT_ENABLED_DISABLED,
        "enabled"
    },
    {
        "aycdoom_mouse_accel",
        "Input > Mouse Acceleration (Horizontal)",
        "Mouse Acceleration (Horizontal)",
        "Acceleration factor for fast horizontal mouse movement.",
        NULL,
        "input",
        OPT_ACCELERATION,
        "2.0"
    },
    {
        "aycdoom_mouse_threshold",
        "Input > Mouse Acceleration Threshold (Horizontal)",
        "Mouse Acceleration Threshold (Horizontal)",
        "Horizontal mouse speed above which acceleration is applied.",
        NULL,
        "input",
        OPT_THRESHOLD,
        "10"
    },
    {
        "aycdoom_mouse_accel_y",
        "Input > Mouse Acceleration (Vertical)",
        "Mouse Acceleration (Vertical)",
        "Acceleration factor for fast vertical mouse movement.",
        NULL,
        "input",
        OPT_ACCELERATION,
        "1.0"
    },
    {
        "aycdoom_mouse_threshold_y",
        "Input > Mouse Acceleration Threshold (Vertical)",
        "Mouse Acceleration Threshold (Vertical)",
        "Vertical mouse speed above which acceleration is applied.",
        NULL,
        "input",
        OPT_THRESHOLD,
        "0"
    },

    // -----------------------------------------------------------------
    // Compatibility
    // -----------------------------------------------------------------
    {
        "aycdoom_vanilla_savegame_limit",
        "Compatibility > Vanilla Savegame Limit",
        "Vanilla Savegame Limit",
        "Refuse to save games larger than the original engine could "
        "load.",
        NULL,
        "compat",
        OPT_ENABLED_DISABLED,
        "enabled"
    },
    {
        "aycdoom_vanilla_demo_limit",
        "Compatibility > Vanilla Demo Limit",
        "Vanilla Demo Limit",
        "Stop recording demos at the size limit of the original engine.",
        NULL,
        "compat",
        OPT_ENABLED_DISABLED,
        "enabled"
    },

    { NULL, NULL, NULL, NULL, NULL, NULL, {{0}}, NULL },
};

static struct retro_core_options_v2 options_us =
{
    option_cats_us,
    option_defs_us
};

// Registers the options with the frontend, falling back to the older
// option interfaces when the frontend does not support version 2.
static void libretro_set_core_options(retro_environment_t environ_cb,
                                      bool *categories_supported)
{
    unsigned version = 0;
    size_t num_options = 0;
    size_t i;

    *categories_supported = false;

    if (!environ_cb)
    {
        return;
    }

    if (!environ_cb(RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION, &version))
    {
        version = 0;
    }

    if (version >= 2)
    {
        *categories_supported =
            environ_cb(RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2, &options_us);
        return;
    }

    while (option_defs_us[num_options].key != NULL)
    {
        num_options++;
    }

    if (version >= 1)
    {
        // Version 1: same definitions without categories.
        struct retro_core_option_definition *defs_v1 =
            calloc(num_options + 1, sizeof(*defs_v1));

        if (defs_v1 == NULL)
        {
            return;
        }

        for (i = 0; i < num_options; i++)
        {
            const struct retro_core_option_v2_definition *v2 =
                &option_defs_us[i];
            size_t j;

            defs_v1[i].key = v2->key;
            defs_v1[i].desc = v2->desc;
            defs_v1[i].info = v2->info;
            defs_v1[i].default_value = v2->default_value;

            for (j = 0; j < RETRO_NUM_CORE_OPTION_VALUES_MAX - 1
                        && v2->values[j].value != NULL; j++)
            {
                defs_v1[i].values[j].value = v2->values[j].value;
                defs_v1[i].values[j].label = v2->values[j].label;
            }
        }

        environ_cb(RETRO_ENVIRONMENT_SET_CORE_OPTIONS, defs_v1);
        free(defs_v1);
    }
    else
    {
        // Version 0: "Description; default|value|value..." strings.
        struct retro_variable *variables =
            calloc(num_options + 1, sizeof(*variables));
        char **values_buf = calloc(num_options, sizeof(char *));

        if (variables == NULL || values_buf == NULL)
        {
            free(variables);
            free(values_buf);
            return;
        }

        for (i = 0; i < num_options; i++)
        {
            const struct retro_core_option_v2_definition *v2 =
                &option_defs_us[i];
            size_t len = strlen(v2->desc) + 3;
            size_t j;

            for (j = 0; v2->values[j].value != NULL; j++)
            {
                len += strlen(v2->values[j].value) + 1;
            }

            values_buf[i] = calloc(len, 1);

            if (values_buf[i] == NULL)
            {
                continue;
            }

            // The default value comes first.
            strcpy(values_buf[i], v2->desc);
            strcat(values_buf[i], "; ");
            strcat(values_buf[i], v2->default_value);

            for (j = 0; v2->values[j].value != NULL; j++)
            {
                if (strcmp(v2->values[j].value, v2->default_value) != 0)
                {
                    strcat(values_buf[i], "|");
                    strcat(values_buf[i], v2->values[j].value);
                }
            }

            variables[i].key = v2->key;
            variables[i].value = values_buf[i];
        }

        environ_cb(RETRO_ENVIRONMENT_SET_VARIABLES, variables);

        for (i = 0; i < num_options; i++)
        {
            free(values_buf[i]);
        }

        free(values_buf);
        free(variables);
    }
}

#endif
