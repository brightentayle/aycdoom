//
// AYCDoom - libretro port of Crispy Doom
//
// Core option definitions (RetroArch: Quick Menu > Core Options).
//
// These hold the baseline settings of crispy-doom-setup (video mode,
// sound devices, analog/mouse tuning, compatibility) and all the settings
// of Crispy Doom's Crispness menu, which the core leaves out. Game
// controls are not here: the gamepad is rebound in Quick Menu > Controls,
// and the keyboard and mouse bindings are Crispy Doom's own, set in its
// setup program (General > Boot Into Setup).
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

// RetroArch has one level of categories, listed in the order in which
// their first option appears below: General, Gameplay, HUD/Menus,
// Automap, Video, Audio, Input, Demos, Vanilla-Breaking, Skins,
// Multiplayer, Compatibility.
static struct retro_core_option_v2_category option_cats_us[] =
{
    {
        "general",
        "General",
        "How the core starts."
    },
    {
        "gameplay",
        "Gameplay",
        "Weapon bobbing, weapon attack alignment and recoil pitch."
    },
    {
        "hud",
        "HUD/Menus",
        "HUD colors, crosshair, level stats and time, secret messages, "
        "the default difficulty and the main menu layout."
    },
    {
        "automap",
        "Automap",
        "Automap colors and lines, player coordinates."
    },
    {
        "video",
        "Visuals",
        "Rendering resolution, aspect ratio, framerate limit, "
        "translucency, lighting, brightmaps, blood and corpses."
    },
    {
        "audio",
        "Audio",
        "Sound effects device, music synthesizer, sample rate, sound "
        "channels and Crispy Doom's sound fixes."
    },
    {
        "input",
        "Input",
        "Keyboard and mouse on/off, running, free look, mouse look, "
        "arrow/D-pad turning, gamepad stick tuning and mouse acceleration. Game controls are bound in Quick Menu > Controls "
        "(gamepad) or in Setup (keyboard and mouse, see General > Boot "
        "Into Setup)."
    },
    {
        "demos",
        "Demos",
        "Demo timer and progress bar, \"Use\" button timer."
    },
    {
        "vanilla",
        "Vanilla-Breaking",
        "Settings that change how the game plays compared with the "
        "original: vertical aiming, jumping, walking over and under "
        "monsters, projectile self-damage, the intermission delay. Single "
        "player and local multiplayer only (not in demos)."
    },
    {
        "skins",
        "Skins",
        "The Doom Legacy skins of the players (1 to 16 in DOOM, 1 to 4 in "
        "Heretic, 1 to 8 in Hexen and Strife), and their palette."
    },
    {
        "multiplayer",
        "Multiplayer",
        "How the screen is split between players; what the players spawn "
        "with and keep when they die (local games only, not in demos)."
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

// Crispy Doom's "never / in Automap / always" HUD widget settings.
#define OPT_WIDGET \
    { \
        { "off",     "Never" }, \
        { "automap", "In Automap" }, \
        { "always",  "Always" }, \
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

// Crispy Doom's own default: smooth lighting is on in the true color build.
#ifdef CRISPY_TRUECOLOR
#define SMOOTHLIGHT_DEFAULT "enabled"
#else
#define SMOOTHLIGHT_DEFAULT "disabled"
#endif

// The options from "aycdoom_extautomap" on are the settings of Crispy
// Doom's Crispness menu (see lr_crispness.c); their defaults are Crispy
// Doom's.
static struct retro_core_option_v2_definition option_defs_us[] =
{
    // -----------------------------------------------------------------
    // General
    // -----------------------------------------------------------------
    {
        "aycdoom_boot_setup",
        "General > Boot Into Setup",
        "Boot Into Setup",
        "ON starts with the game's setup program (crispy-doom-setup, "
        "crispy-heretic-setup...), to set up the keyboard and mouse "
        "controls or warp to a level; its \"Save parameters and launch\" "
        "button then starts the game. OFF starts the game directly. Takes "
        "effect when content is loaded or reset.",
        NULL,
        "general",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_graphical_startup",
        "General > Graphical Startup",
        "Graphical Startup",
        "Hexen starts with its original loading screen: the startup picture "
        "with the \"orb\" music, filling with notches as it loads, before "
        "the title screen. A key or button skips it. Takes effect when "
        "content is loaded.",
        NULL,
        "general",
        OPT_OFF_ON,
        "disabled"
    },

    // -----------------------------------------------------------------
    // Gameplay (Crispness: Tactical, Physical)
    // -----------------------------------------------------------------
    {
        "aycdoom_bobfactor",
        "Gameplay > Player View/Weapon Bobbing",
        "Player View/Weapon Bobbing",
        "How much the view and the weapon bob while walking.",
        NULL,
        "gameplay",
        {
            { "full", "Full" },
            { "75",   "75%" },
            { "off",  "OFF" },
            { NULL, NULL },
        },
        "full"
    },
    {
        "aycdoom_centerweapon",
        "Gameplay > Weapon Attack Alignment",
        "Weapon Attack Alignment",
        "Where the weapon is while firing. OFF: where its bobbing left "
        "it, as in the original. Centered: back in the middle. Bobbing: "
        "it keeps bobbing. Has no effect with bobbing OFF.",
        NULL,
        "gameplay",
        {
            { "off",      "OFF" },
            { "centered", "Centered" },
            { "bobbing",  "Bobbing" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_pitch",
        "Gameplay > Weapon Recoil Pitch",
        "Weapon Recoil Pitch",
        "The view kicks up a little when firing.",
        NULL,
        "gameplay",
        OPT_OFF_ON,
        "disabled"
    },

    // -----------------------------------------------------------------
    // HUD/Menus (Crispness: Crosshair, and some of Visual, Tactical and
    // Navigational)
    // -----------------------------------------------------------------
    {
        "aycdoom_coloredhud",
        "HUD/Menus > Colorize HUD Elements",
        "Colorize HUD Elements",
        "Color the numbers of the status bar by value (health, armor, "
        "ammo), the HUD texts, or both.",
        NULL,
        "hud",
        {
            { "off",       "OFF" },
            { "statusbar", "Status Bar" },
            { "texts",     "HUD Texts" },
            { "both",      "Both" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_neghealth",
        "HUD/Menus > Negative Player Health",
        "Negative Player Health",
        "The status bar shows health below zero when the player dies.",
        NULL,
        "hud",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_crosshair",
        "HUD/Menus > Draw Crosshair",
        "Draw Crosshair",
        "Static: in the middle of the screen. Projected: where the shots "
        "will go, following the vertical aim.",
        NULL,
        "hud",
        {
            { "off",       "OFF" },
            { "static",    "Static" },
            { "projected", "Projected" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_crosshair_raven",
        "HUD/Menus > Draw Crosshair",
        "Draw Crosshair",
        "Heretic, Hexen: draw a crosshair in the middle of the screen, "
        "opaque or partly see-through.",
        NULL,
        "hud",
        {
            { "off", "OFF" },
            { "opaque", "Opaque" },
            { "translucent", "Translucent" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_crosshair_strife",
        "HUD/Menus > Draw Crosshair",
        "Draw Crosshair",
        "Strife: draw a crosshair in the middle of the screen.",
        NULL,
        "hud",
        {
            { "disabled", "OFF" },
            { "enabled", "ON" },
            { NULL, NULL },
        },
        "disabled"
    },
    {
        "aycdoom_crosshairtype",
        "HUD/Menus > Crosshair Shape",
        "Crosshair Shape",
        "Shape of the crosshair.",
        NULL,
        "hud",
        {
            { "cross",   "Cross" },
            { "chevron", "Chevron" },
            { "dot",     "Dot" },
            { NULL, NULL },
        },
        "cross"
    },
    {
        "aycdoom_crosshairtype_raven",
        "HUD/Menus > Crosshair Shape",
        "Crosshair Shape",
        "Heretic, Hexen: shape of the crosshair.",
        NULL,
        "hud",
        {
            { "dot", "Dot" },
            { "cross1", "Cross 1" },
            { "cross2", "Cross 2" },
            { NULL, NULL },
        },
        "dot"
    },
    {
        "aycdoom_crosshaircolor_heretic",
        "HUD/Menus > Crosshair Color",
        "Crosshair Color",
        "Heretic: color of the crosshair. Gold: as the status bar "
        "numbers. White: as the messages. Green: as the numbers of the "
        "fullscreen HUD.",
        NULL,
        "hud",
        {
            { "gold", "Gold" },
            { "white", "White" },
            { "green", "Green" },
            { NULL, NULL },
        },
        "gold"
    },
    {
        "aycdoom_crosshaircolor_hexen",
        "HUD/Menus > Crosshair Color",
        "Crosshair Color",
        "Hexen: color of the crosshair. Gold: as the status bar "
        "numbers. White: as the messages. Red: as the numbers of the "
        "fullscreen HUD.",
        NULL,
        "hud",
        {
            { "gold", "Gold" },
            { "white", "White" },
            { "red", "Red" },
            { NULL, NULL },
        },
        "gold"
    },
    {
        "aycdoom_crosshairhealth",
        "HUD/Menus > Color Indicates Health",
        "Color Indicates Health",
        "The color of the crosshair shows the player's health.",
        NULL,
        "hud",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_crosshairtarget",
        "HUD/Menus > Highlight on Target",
        "Highlight on Target",
        "The crosshair lights up when it is over a monster.",
        NULL,
        "hud",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_automapstats",
        "HUD/Menus > Show Level Stats",
        "Show Level Stats",
        "Show the kills, items and secrets of the level. Status Bar: in "
        "one line above the status bar.",
        NULL,
        "hud",
        {
            { "off",       "Never" },
            { "automap",   "In Automap" },
            { "always",    "Always" },
            { "statusbar", "Status Bar" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_statsformat",
        "HUD/Menus > Level Stats Format",
        "Level Stats Format",
        "Ratio: found/total. Remaining: how many are left. Percent: the "
        "percentage found. Boolean: whether all were found.",
        NULL,
        "hud",
        {
            { "ratio",     "Ratio" },
            { "remaining", "Remaining" },
            { "percent",   "Percent" },
            { "boolean",   "Boolean" },
            { NULL, NULL },
        },
        "ratio"
    },
    {
        "aycdoom_leveltime",
        "HUD/Menus > Show Level Time",
        "Show Level Time",
        "Show the time spent in the level.",
        NULL,
        "hud",
        OPT_WIDGET,
        "off"
    },
    {
        "aycdoom_secretmessage",
        "HUD/Menus > Report Revealed Secrets",
        "Report Revealed Secrets",
        "Show a message when a secret is found. Count: also how many of "
        "the level's secrets have been found.",
        NULL,
        "hud",
        {
            { "off",   "OFF" },
            { "on",    "ON" },
            { "count", "Count" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_defaultskill",
        "HUD/Menus > Default Difficulty",
        "Default Difficulty",
        "Difficulty selected first in the New Game menu.",
        NULL,
        "hud",
        {
            { "itytd",     "I'm Too Young to Die" },
            { "hntr",      "Hey, Not Too Rough" },
            { "hmp",       "Hurt Me Plenty" },
            { "uv",        "Ultra-Violence" },
            { "nightmare", "Nightmare!" },
            { NULL, NULL },
        },
        "hmp"
    },
    {
        "aycdoom_defaultskill_heretic",
        "HUD/Menus > Default Difficulty",
        "Default Difficulty",
        "Heretic: difficulty selected first in the New Game menu.",
        NULL,
        "hud",
        {
            { "wetnurse", "Thou Needeth a Wet-Nurse" },
            { "yellowbellies", "Yellowbellies-R-Us" },
            { "bringest", "Bringest Them Oneth" },
            { "smitemeister", "Thou Art a Smite-Meister" },
            { "blackplague", "Black Plague Possesses Thee" },
            { NULL, NULL },
        },
        "bringest"
    },
    {
        "aycdoom_defaultskill_hexen",
        "HUD/Menus > Default Difficulty",
        "Default Difficulty",
        "Hexen: difficulty selected first in the New Game menu. Each "
        "class has its own names for them: Squire, Knight, Warrior, "
        "Berserker and Titan for the Fighter; Altar Boy, Acolyte, "
        "Priest, Cardinal and Pope for the Cleric; Apprentice, "
        "Enchanter, Sorcerer, Warlock and Archimage for the Mage.",
        NULL,
        "hud",
        {
            { "veryeasy", "Very Easy" },
            { "easy", "Easy" },
            { "medium", "Medium" },
            { "hard", "Hard" },
            { "veryhard", "Very Hard" },
            { NULL, NULL },
        },
        "medium"
    },
    {
        "aycdoom_defaultskill_strife",
        "HUD/Menus > Default Difficulty",
        "Default Difficulty",
        "Strife: difficulty selected first in the New Game menu.",
        NULL,
        "hud",
        {
            { "training", "Training" },
            { "rookie", "Rookie" },
            { "veteran", "Veteran" },
            { "elite", "Elite" },
            { "bloodbath", "Bloodbath" },
            { NULL, NULL },
        },
        "rookie"
    },
    {
        "aycdoom_menulayout",
        "HUD/Menus > Main Menu Layout",
        "Main Menu Layout",
        "Default: the main menu of the game that runs (DOOM and The "
        "Ultimate DOOM have \"Read This!\", DOOM II and Final DOOM have "
        "not). DOOM: New Game, Options, Load Game, Save Game, Read This!, "
        "Quit Game. DOOM II: no Read This!. Heretic/Hexen: Game Files, "
        "which opens Load Game and Save Game. Strife has DOOM's items "
        "(Default). Each game keeps its own logo, lettering and spacing "
        "between the items with every layout. F1 shows the help screens "
        "either way.",
        NULL,
        "hud",
        {
            { "default", "Default" },
            { "doom",    "DOOM" },
            { "doom2",   "DOOM II" },
            { "raven",   "Heretic/Hexen" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_black_borders",
        "HUD/Menus > Black HUD Borders",
        "Black HUD Borders",
        "Black instead of the FLOOR7_2 (DOOM) or GRNROCK (DOOM II) pattern "
        "around a view shrunk with the screen size, and beside a status "
        "bar narrower than the screen; the bevelled edge (BRDR_*) goes "
        "too.",
        NULL,
        "hud",
        OPT_OFF_ON,
        "disabled"
    },

    // -----------------------------------------------------------------
    // Automap (Crispness: Navigational)
    // -----------------------------------------------------------------
    {
        "aycdoom_extautomap",
        "Automap > Extended Automap Colors",
        "Extended Automap Colors",
        "More colors in the automap: locked doors in the color of their "
        "key, exits, teleporters and revealed secret sectors.",
        NULL,
        "automap",
        OPT_OFF_ON,
        "enabled"
    },
    {
        "aycdoom_smoothmap",
        "Automap > Smooth Automap Lines",
        "Smooth Automap Lines",
        "Draw the automap with anti-aliased lines.",
        NULL,
        "automap",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_playercoords",
        "Automap > Show Player Coords",
        "Show Player Coords",
        "Show the map coordinates and the angle of the player in the "
        "automap.",
        NULL,
        "automap",
        {
            { "off",     "Never" },
            { "automap", "In Automap" },
            { NULL, NULL },
        },
        "off"
    },

    // -----------------------------------------------------------------
    // Video (Crispness: Rendering, Visual)
    // -----------------------------------------------------------------
    {
        "aycdoom_hires",
        "Visuals > Hi-Res Rendering",
        "Hi-Res Rendering",
        "Crispy Doom's high resolution rendering. OFF renders the "
        "original 320x200 picture, shown as 320x240 with aspect ratio "
        "correction. ON renders twice as many pixels each way: 640x400, "
        "shown as 640x480. A wider Aspect Ratio widens either one.",
        NULL,
        "video",
        OPT_OFF_ON,
        "enabled"
    },
    {
        "aycdoom_widescreen",
        "Visuals > Aspect Ratio",
        "Aspect Ratio",
        "Shape of the picture: the wider ratios show more of the scene to "
        "the sides. Needs Aspect Ratio Correction.",
        NULL,
        "video",
        {
            { "off",   "4:3" },
            { "3:2",   NULL },
            { "16:10", NULL },
            { "16:9",  NULL },
            { "21:9",  NULL },
            { NULL, NULL },
        },
        "16:9"
    },
    {
        "aycdoom_aspect_correction",
        "Visuals > Aspect Ratio Correction",
        "Aspect Ratio Correction",
        "Stretch the picture vertically by 20% as on the original 4:3 "
        "displays. When disabled, pixels are square and the Aspect Ratio "
        "setting has no effect.",
        NULL,
        "video",
        OPT_ENABLED_DISABLED,
        "enabled"
    },
    {
        "aycdoom_framerate",
        "Visuals > Framerate Limit",
        "Framerate Limit",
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
    {
        "aycdoom_gamma",
        "Visuals > Gamma Correction",
        "Gamma Correction",
        "Brightens the picture (0.5 to 4: the original game's levels 1 "
        "to 4 and the half levels beside them) or darkens it (-0.8 to "
        "-4). The "
        "game's gamma key (F11) still cycles through the levels, until "
        "this option changes or the game starts again.",
        NULL,
        "video",
        {
            { "-4",   "-4" },
            { "-3.6", "-3.6" },
            { "-3.2", "-3.2" },
            { "-2.8", "-2.8" },
            { "-2.4", "-2.4" },
            { "-2.0", "-2.0" },
            { "-1.6", "-1.6" },
            { "-1.2", "-1.2" },
            { "-0.8", "-0.8" },
            { "off",  "OFF" },
            { "0.5",  "0.5" },
            { "1",    "1" },
            { "1.5",  "1.5" },
            { "2",    "2" },
            { "2.5",  "2.5" },
            { "3",    "3" },
            { "3.5",  "3.5" },
            { "4",    "4" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_detail",
        "Visuals > Graphic Detail",
        "Graphic Detail",
        "Heretic, Hexen and Strife: how finely the view is drawn across. "
        "High draws every column of pixels; Low draws columns two pixels "
        "wide, as the original DOOM's low detail; Potato, four pixels "
        "wide, as FastDoom's Potato detail. Blockier and faster, for slow "
        "devices. In DOOM, Graphic Detail is in the game's Options menu, "
        "with Potato after High and Low.",
        NULL,
        "video",
        {
            { "high",   "High" },
            { "low",    "Low" },
            { "potato", "Potato" },
            { NULL, NULL },
        },
        "high"
    },
    {
        "aycdoom_textureless_visplanes",
        "Visuals > Textureless Visplanes",
        "Textureless Visplanes",
        "Draw floors and ceilings (visplanes) without their textures, each "
        "in one color, the most common color of its flat, as FastDoom does. "
        "ON keeps their lighting (darker in dark places and with distance), "
        "as FastDoom's Flat visplanes; Fullbright draws them at full "
        "brightness, as its Flatter visplanes, though light amplification "
        "and invulnerability still color them. Faster to draw.",
        NULL,
        "video",
        {
            { "off",        "OFF" },
            { "lit",        "ON" },
            { "fullbright", "Fullbright" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_textureless_walls",
        "Visuals > Textureless Walls",
        "Textureless Walls",
        "Draw walls without their textures, each in one color, the most "
        "common color of its texture, as FastDoom does; see-through middle "
        "textures (such as fences and grates) keep their outline. ON keeps "
        "their lighting, as FastDoom's Flat walls; Fullbright draws them at "
        "full brightness, as its Flatter walls, though light amplification "
        "and invulnerability still color them. Strife's translucent walls "
        "keep their textures. Faster to draw.",
        NULL,
        "video",
        {
            { "off",        "OFF" },
            { "lit",        "ON" },
            { "fullbright", "Fullbright" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_textureless_sky",
        "Visuals > Textureless Sky",
        "Textureless Sky",
        "Draw the sky without its texture, in one color: the most common "
        "color of the sky texture in use, so that each level's sky keeps "
        "its own color (in Hexen, of both layers of a sky of two, and the "
        "color changes with the sky in a lightning flash).",
        NULL,
        "video",
        {
            { "off", "OFF" },
            { "on",  "ON" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_translucency",
        "Visuals > Enable Translucency",
        "Enable Translucency",
        "Draw projectiles (fireballs, plasma), some items (such as the "
        "Soul Sphere), or both, partly see-through.",
        NULL,
        "video",
        {
            { "off",         "OFF" },
            { "projectiles", "Projectiles" },
            { "items",       "Items" },
            { "both",        "Both" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_translucency_raven",
        "Visuals > Enable Translucency",
        "Enable Translucency",
        "Heretic, Hexen: draw projectiles, the flashes of the weapons, "
        "or both, partly see-through.",
        NULL,
        "video",
        {
            { "off", "OFF" },
            { "projectiles", "Projectiles" },
            { "flashes", "Weapon Flashes" },
            { "both", "Both" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_translucency_strife",
        "Visuals > Enable Translucency",
        "Enable Translucency",
        "Strife: draw projectiles partly see-through, in addition to "
        "what the game itself draws see-through.",
        NULL,
        "video",
        {
            { "off", "OFF" },
            { "projectiles", "Projectiles" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_smoothlight",
        "Visuals > Smooth Diminishing Lighting",
        "Smooth Diminishing Lighting",
        "Light fades with distance in fine steps instead of the visible "
        "bands of the original.",
        NULL,
        "video",
        OPT_OFF_ON,
        SMOOTHLIGHT_DEFAULT
    },
    {
        "aycdoom_brightmaps",
        "Visuals > Apply Brightmaps to",
        "Apply Brightmaps to",
        "Keep the glowing parts of wall textures (lamps, switches, "
        "screens) and of items at full brightness in dark places.",
        NULL,
        "video",
        {
            { "off",     "None" },
            { "walls",   "Walls" },
            { "items",   "Items" },
            { "both",    "Both" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_coloredblood",
        "Visuals > Colored Blood",
        "Colored Blood",
        "Blood: monsters bleed in their own color (blue Cacodemons, green "
        "Barons and Hell Knights). All: in addition, Spectres bleed "
        "Spectre-like blood and Lost Souls bleed puffs. Always off in "
        "Chex Quest.",
        NULL,
        "video",
        {
            { "off",   "OFF" },
            { "blood", "Blood" },
            { "all",   "All" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_flipcorpses",
        "Visuals > Randomly Mirrored Corpses",
        "Randomly Mirrored Corpses",
        "Mirror corpses, blood and death animations at random, for "
        "variety. Always off in Chex Quest.",
        NULL,
        "video",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_alt_gauntlet",
        "Visuals > Alt. Gauntlet Animation",
        "Alt. Gauntlet Animation",
        "Hexen: the Fighter's one-two-three punch with his Spiked "
        "Gauntlets, which takes three hits in a row, swings the right "
        "fist, then the left, then the right, instead of the right fist "
        "three times; the next three hits in a row go left, right, left, "
        "and so on until a punch misses. Only the drawing changes: demos "
        "and saved games are the same.",
        NULL,
        "video",
        OPT_OFF_ON,
        "disabled"
    },

    // Accessibility (Chocolate Doom's setup)
    {
        "aycdoom_a11y_sector_lighting",
        "Visuals > Flickering Sector Lighting",
        "Flickering Sector Lighting",
        "Lights that flicker, glow, strobe and flash in the levels. OFF "
        "keeps them steady.",
        NULL,
        "video",
        OPT_OFF_ON,
        "enabled"
    },
    {
        "aycdoom_a11y_weapon_flash",
        "Visuals > Weapon Flash Lighting",
        "Weapon Flash Lighting",
        "The light a weapon throws on the walls when it fires; in Heretic, "
        "that of the Gauntlets and the Torch, in Hexen the Torch's. OFF "
        "keeps the light as it is.",
        NULL,
        "video",
        OPT_OFF_ON,
        "enabled"
    },
    {
        "aycdoom_a11y_weapon_pspr",
        "Visuals > Weapon Flash Sprite",
        "Weapon Flash Sprite",
        "The muzzle flash drawn over the weapon when it fires.",
        NULL,
        "video",
        OPT_OFF_ON,
        "enabled"
    },
    {
        "aycdoom_a11y_palette_changes",
        "Visuals > Palette Changes",
        "Palette Changes",
        "The screen tinted red when hurt, gold when picking up an item, "
        "green with the radiation suit... OFF keeps the colors as they "
        "are.",
        NULL,
        "video",
        OPT_OFF_ON,
        "enabled"
    },
    {
        "aycdoom_a11y_invul_colormap",
        "Visuals > Invulnerability Colormap",
        "Invulnerability Colormap",
        "The picture turned white (DOOM) or gray (Heretic) while "
        "invulnerable.",
        NULL,
        "video",
        OPT_OFF_ON,
        "enabled"
    },
    {
        "aycdoom_a11y_weapon_palette",
        "Visuals > Ultimate Weapon Palette",
        "Ultimate Weapon Palette",
        "The screen flashing as the ultimate weapons (Hexen's, Strife's "
        "Sigil) fire.",
        NULL,
        "video",
        OPT_OFF_ON,
        "enabled"
    },
    {
        "aycdoom_a11y_extra_lighting",
        "Visuals > Extra Lighting",
        "Extra Lighting",
        "Lights up the whole level by 0 to 8 steps, as the light of a "
        "weapon firing does.",
        NULL,
        "video",
        {
            { "0", "0" },
            { "1", "1" },
            { "2", "2" },
            { "3", "3" },
            { "4", "4" },
            { "5", "5" },
            { "6", "6" },
            { "7", "7" },
            { "8", "8" },
            { NULL, NULL },
        },
        "0"
    },

    // -----------------------------------------------------------------
    // Audio (Crispness: Audible)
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
    {
        "aycdoom_soundfull",
        "Audio > Play Sounds in Full Length",
        "Play Sounds in Full Length",
        "Let sounds play to the end: the weapons get their own sound "
        "source, so firing does not cut off the player's other sounds, "
        "and boss sounds play out.",
        NULL,
        "audio",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_soundfix",
        "Audio > Misc. Sound Fixes",
        "Misc. Sound Fixes",
        "Fix sound bugs of the original game, mostly around doors and "
        "locked doors.",
        NULL,
        "audio",
        OPT_OFF_ON,
        "enabled"
    },
    {
        "aycdoom_sndchannels",
        "Audio > Sound Channels",
        "Sound Channels",
        "How many sound effects can play at the same time. Has no effect "
        "on the PC Speaker.",
        NULL,
        "audio",
        {
            { "8",  NULL },
            { "16", NULL },
            { "32", NULL },
            { NULL, NULL },
        },
        "8"
    },
    {
        "aycdoom_soundmono",
        "Audio > Mono SFX",
        "Mono SFX",
        "Play all sound effects in mono instead of stereo.",
        NULL,
        "audio",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_lvlwpnsnd",
        "Audio > Align Weapon Volumes",
        "Align Weapon Volumes",
        "Heretic: the Gauntlets of the Necromancer and the Dragon Claw "
        "sound quieter when the player uses them, closer to the volume of "
        "the other weapons.",
        NULL,
        "audio",
        {
            { "disabled", "OFF" },
            { "enabled", "ON" },
            { NULL, NULL },
        },
        "disabled"
    },

    // -----------------------------------------------------------------
    // Input (bindings live in Quick Menu > Controls)
    // -----------------------------------------------------------------
    {
        "aycdoom_kbm",
        "Input > Keyboard and Mouse Controls",
        "Keyboard and Mouse Controls",
        "Player one plays with the keyboard and the mouse as well as with "
        "the gamepad, whatever the Device Type of port 1 (even None). "
        "Turn OFF if they get in the way of the game: the gamepad keeps "
        "working. Setup always reads them, to set their controls.",
        NULL,
        "input",
        OPT_OFF_ON,
        "enabled"
    },
    {
        "aycdoom_always_run",
        "Input > Always Run",
        "Always Run",
        "Run without holding the Run button. The Run button then walks. "
        "Can also be toggled in game with the Toggle Always Run button "
        "(Caps Lock on the keyboard). SR50: running, strafing goes up to "
        "the top speed (50, as vanilla's Strafe On with a strafe key; "
        "Hexen: the class's) from the running 40, without holding Strafe "
        "On, so turning still works; a tic that turns strafes at 40, the "
        "most vanilla controls can while turning. In Heretic, Hexen and "
        "Strife, L2 is Shift (the inventory and flying) rather than Run: "
        "running comes from this option and Toggle Always Run (L3).",
        NULL,
        "input",
        {
            { "disabled", "OFF" },
            { "enabled",  "ON" },
            { "sr50",     "SR50" },
            { NULL, NULL },
        },
        "disabled"
    },
    {
        "aycdoom_freelook",
        "Input > Allow Free Look",
        "Allow Free Look",
        "Look up and down with the Look Up, Look Down and Center View "
        "controls, the right stick of the gamepad and the Mouse Look "
        "button. Spring: the view recenters when they are released. "
        "Lock: the view stays where it was left.",
        NULL,
        "input",
        {
            { "off",    "OFF" },
            { "spring", "Spring" },
            { "lock",   "Lock" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_freelook_hh",
        "Input > Free Look Mode",
        "Free Look Mode",
        "Heretic, Hexen, Strife: how the view behaves after looking up "
        "and down with the Look Up, Look Down and Center View controls, "
        "the right stick of the gamepad and the Mouse Look button. "
        "Lock: it stays where it was left. Spring: it recenters when "
        "they are released.",
        NULL,
        "input",
        {
            { "lock", "Lock" },
            { "spring", "Spring" },
            { NULL, NULL },
        },
        "lock"
    },
    {
        "aycdoom_mouselook",
        "Input > Permanent Mouse Look",
        "Permanent Mouse Look",
        "Moving the mouse forward and backward always looks up and down, "
        "without holding the Mouse Look button.",
        NULL,
        "input",
        OPT_OFF_ON,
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
        "aycdoom_arrow_turn_speed",
        "Input > Arrow/D-Pad Turn Sensitivity",
        "Arrow/D-Pad Turn Sensitivity",
        "Turning speed of the Turn Left and Turn Right keys (the arrow "
        "keys by default) and the D-pad, when walking (10 is normal).",
        NULL,
        "input",
        OPT_SENSITIVITY,
        "10"
    },
    {
        "aycdoom_arrow_turn_speed_run",
        "Input > Arrow/D-Pad Turn Sensitivity (Running)",
        "Arrow/D-Pad Turn Sensitivity (Running)",
        "Turning speed of the Turn Left and Turn Right keys (the arrow "
        "keys by default) and the D-pad, when running: with the Run "
        "button held, or with Always Run on (10 is normal).",
        NULL,
        "input",
        OPT_SENSITIVITY,
        "10"
    },
    {
        "aycdoom_quickturn",
        "Input > Double-Tap for 180 Turn",
        "Double-Tap for 180 Turn",
        "Pressing Turn Left or Turn Right (the arrow keys by default, the "
        "D-pad) twice quickly, or pushing the right stick sideways twice "
        "quickly, turns the player around, not while strafing. How "
        "quickly: Double-Tap Sensitivity. The Turn 180 button (R3) turns "
        "around the same way whether this is on or not.",
        NULL,
        "input",
        OPT_OFF_ON,
        "enabled"
    },
    {
        "aycdoom_quickturn_window",
        "Input > Double-Tap Sensitivity",
        "Double-Tap Sensitivity",
        "The time the second press of a 180 turn must come within, for "
        "the turn keys, the D-pad and the right stick alike: longer "
        "catches slower double taps, shorter keeps quick turning back and "
        "forth from turning around.",
        NULL,
        "input",
        {
            { "100", "100 ms" },
            { "150", "150 ms" },
            { "200", "200 ms" },
            { "250", "250 ms" },
            { "300", "300 ms" },
            { NULL, NULL },
        },
        "200"
    },
    {
        "aycdoom_shorttics",
        "Input > Shorttic Turning",
        "Shorttic Turning",
        "Turn in the coarse steps of the original game recording a demo "
        "(as Chocolate and Crispy Doom's -shorttics), whether a demo is "
        "recorded or not. Small turns add up over the next tics.",
        NULL,
        "input",
        OPT_OFF_ON,
        "disabled"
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
        "needs Allow Free Look.",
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
        "right by default) opens doors and presses switches.",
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
    // Demos (Crispness: Demos)
    // -----------------------------------------------------------------
    {
        "aycdoom_demotimer",
        "Demos > Show Demo Timer",
        "Show Demo Timer",
        "Show the time of the demo being recorded, played back, or both.",
        NULL,
        "demos",
        {
            { "off",      "OFF" },
            { "record",   "Recording" },
            { "playback", "Playback" },
            { "both",     "Both" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_demotimerdir",
        "Demos > Playback Timer Direction",
        "Playback Timer Direction",
        "Count the playback timer up from the start of the demo, or down "
        "to its end. Needs Show Demo Timer set to Playback or Both.",
        NULL,
        "demos",
        {
            { "forward",  "Forward" },
            { "backward", "Backward" },
            { NULL, NULL },
        },
        "forward"
    },
    {
        "aycdoom_demobar",
        "Demos > Show Demo Progress Bar",
        "Show Demo Progress Bar",
        "Show how far a demo has played, as a bar at the bottom of the "
        "screen.",
        NULL,
        "demos",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_btusetimer",
        "Demos > \"Use\" Button Timer",
        "\"Use\" Button Timer",
        "Pressing Use shows the level time at that moment for 2.5 "
        "seconds, for timing runs.",
        NULL,
        "demos",
        OPT_OFF_ON,
        "disabled"
    },

    // -----------------------------------------------------------------
    // Vanilla-Breaking (Crispness: some of Tactical and Physical): single
    // player and local multiplayer only, not in demos
    // -----------------------------------------------------------------
    {
        "aycdoom_freeaim",
        "Vanilla-Breaking > Vertical Aiming",
        "Vertical Aiming",
        "Autoaim: the aim assistance of the original. Direct: shots go "
        "where the player looks. Both: autoaim, or where the player looks "
        "when no target is lined up.",
        NULL,
        "vanilla",
        {
            { "autoaim", "Autoaim" },
            { "direct",  "Direct" },
            { "both",    "Both" },
            { NULL, NULL },
        },
        "autoaim"
    },
    {
        "aycdoom_jump",
        "Vanilla-Breaking > Allow Jumping",
        "Allow Jumping",
        "Jump with the Jump control.",
        NULL,
        "vanilla",
        {
            { "off",  "OFF" },
            { "low",  "Low" },
            { "high", "High" },
            { NULL, NULL },
        },
        "off"
    },
    {
        "aycdoom_overunder",
        "Vanilla-Breaking > Walk Over/Under Monsters",
        "Walk Over/Under Monsters",
        "The player can walk over and under monsters and other things "
        "instead of being blocked as if they reached from floor to "
        "ceiling.",
        NULL,
        "vanilla",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_selfdamage",
        "Vanilla-Breaking > Projectile Self-Damage",
        "Projectile Self-Damage",
        "A projectile (rocket, plasma, fireball...) can hit whoever "
        "launched it, player or monster, once it has left them: a player "
        "outrunning their own rocket, a revenant's homing missile coming "
        "back to it. A monster hurt this way keeps after its target.",
        NULL,
        "vanilla",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_fix_intermission",
        "Vanilla-Breaking > Fix Intermission Delay",
        "Fix Intermission Delay",
        "DOOM II shows the \"Entering\" screen of the next level as DOOM "
        "does, until a button is pressed (4 seconds at most), instead of "
        "going on to the level at once. It changes the game's timing, so "
        "it is off while a demo plays or records, and two copies of the "
        "game playing together (RetroArch netplay) need the same "
        "setting.",
        NULL,
        "vanilla",
        OPT_OFF_ON,
        "disabled"
    },

    // -----------------------------------------------------------------
    // Skins
    // -----------------------------------------------------------------
    {
        "aycdoom_skin_doompal",
        "Skins > Preserve Original PLAYPAL",
        "Preserve Original PLAYPAL",
        "Show the skins in the colors they were drawn in, those of DOOM's "
        "palette, when the game's own palette (PLAYPAL) differs, as with "
        "some custom IWADs: the skins' sprites and status bar faces are "
        "drawn in the game's closest colors, the players' colors (green, "
        "gray, brown, red) included. No change with DOOM's own palette.",
        NULL,
        "skins",
        {
            { "disabled", NULL },
            { "enabled",  NULL },
            { NULL, NULL },
        },
        "disabled"
    },

    // The values after "default" are the skins found in
    // <system>/aycdoom/skins/doom-all, filled in by libretro.c.
    {
        "aycdoom_skin",
        "Skins > Player 1 Skin",
        "Player 1 Skin",
        "The look and sounds of player 1, from the Doom Legacy skins (WAD "
        "files with an S_SKIN lump) in <system>/aycdoom/skins/doom-all/: "
        "the status bar face, the player's sounds (pain, death, "
        "landing...) and sprites (seen by the other players, on the "
        "player's corpses and voodoo dolls, in the Crispy HUD's Health "
        "widget when gibbed, and as \"Our Hero\" in the DOOM II cast). "
        "In Heretic, Hexen and Strife, the skins of the same folder are "
        "recolored to the game's palette and replace the player's sprites "
        "and sounds (all three classes in Hexen, also on the class "
        "screen); frames DOOM has no like of (frozen, burning, the chicken "
        "and the pig) stay the game's. Not in the shareware and demo "
        "versions. The list is read when content is loaded.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p2",
        "Skins > Player 2 Skin",
        "Player 2 Skin",
        "The look and sounds of player 2 in a local multiplayer game "
        "(Setup: Level Warp > Local players) or a multiplayer demo, from the "
        "same skins as player 1, in player 2's colors: player 2's sounds "
        "and sprites, and in DOOM the face of player 2's HUD. Players 2 to "
        "16 in every game.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p3",
        "Skins > Player 3 Skin",
        "Player 3 Skin",
        "The look and sounds of player 3 in a local multiplayer game or a "
        "multiplayer demo, from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p4",
        "Skins > Player 4 Skin",
        "Player 4 Skin",
        "The look and sounds of player 4 in a local multiplayer game or a "
        "multiplayer demo, from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p5",
        "Skins > Player 5 Skin",
        "Player 5 Skin",
        "The look and sounds of player 5 in a local multiplayer game, "
        "from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p6",
        "Skins > Player 6 Skin",
        "Player 6 Skin",
        "The look and sounds of player 6 in a local multiplayer game, "
        "from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p7",
        "Skins > Player 7 Skin",
        "Player 7 Skin",
        "The look and sounds of player 7 in a local multiplayer game, "
        "from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p8",
        "Skins > Player 8 Skin",
        "Player 8 Skin",
        "The look and sounds of player 8 in a local multiplayer game, "
        "from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p9",
        "Skins > Player 9 Skin",
        "Player 9 Skin",
        "The look and sounds of player 9 in a local multiplayer game, "
        "from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p10",
        "Skins > Player 10 Skin",
        "Player 10 Skin",
        "The look and sounds of player 10 in a local multiplayer game, "
        "from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p11",
        "Skins > Player 11 Skin",
        "Player 11 Skin",
        "The look and sounds of player 11 in a local multiplayer game, "
        "from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p12",
        "Skins > Player 12 Skin",
        "Player 12 Skin",
        "The look and sounds of player 12 in a local multiplayer game, "
        "from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p13",
        "Skins > Player 13 Skin",
        "Player 13 Skin",
        "The look and sounds of player 13 in a local multiplayer game, "
        "from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p14",
        "Skins > Player 14 Skin",
        "Player 14 Skin",
        "The look and sounds of player 14 in a local multiplayer game, "
        "from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p15",
        "Skins > Player 15 Skin",
        "Player 15 Skin",
        "The look and sounds of player 15 in a local multiplayer game, "
        "from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },
    {
        "aycdoom_skin_p16",
        "Skins > Player 16 Skin",
        "Player 16 Skin",
        "The look and sounds of player 16 in a local multiplayer game, "
        "from the same skins as player 1.",
        NULL,
        "skins",
        {
            { "default", "Default" },
            { NULL, NULL },
        },
        "default"
    },

    // -----------------------------------------------------------------
    // Multiplayer
    // -----------------------------------------------------------------
    {
        "aycdoom_split2p",
        "Multiplayer > 2P Screen Layout",
        "2P Screen Layout",
        "How the screen is split in a two-player game (Setup: Level Warp > "
        "Local players) or demo. Horizontal: player 1 above, player 2 below. "
        "Vertical: player 1 on the left, player 2 on the right. In Heretic, "
        "Hexen and Strife, three players have the top half for player 1 and "
        "the quarters below for players 2 and 3; four players a quarter "
        "each.",
        NULL,
        "multiplayer",
        {
            { "horizontal", "Horizontal" },
            { "vertical",   "Vertical" },
            { NULL, NULL },
        },
        "horizontal"
    },
    {
        "aycdoom_split3p",
        "Multiplayer > 3P Screen Layout",
        "3P Screen Layout",
        "How the screen is split in a three-player game or demo. "
        "Horizontal: player 1 on the top half, players 2 and 3 on the "
        "quarters below. Vertical: three columns, side by side.",
        NULL,
        "multiplayer",
        {
            { "horizontal", "Horizontal" },
            { "vertical",   "Vertical" },
            { NULL, NULL },
        },
        "horizontal"
    },
    {
        "aycdoom_split4p",
        "Multiplayer > 4P Screen Layout",
        "4P Screen Layout",
        "How the screen is split in a four-player game or demo. Horizontal: "
        "a quarter each. Vertical: four columns, side by side. "
        "Head-to-Head: a quarter each, the players' faces together in the "
        "middle of the screen with their keys and frags.",
        NULL,
        "multiplayer",
        {
            { "horizontal", "Horizontal" },
            { "vertical",   "Vertical" },
            { "headtohead", "Head-to-Head" },
            { NULL, NULL },
        },
        "horizontal"
    },
    {
        "aycdoom_split8p",
        "Multiplayer > 8P Screen Layout",
        "8P Screen Layout",
        "How the screen is split in an eight-player game or demo. Boxed: "
        "two rows of four views. Head-to-Head: the views around the middle "
        "of the screen, where the players' faces are, with their frags.",
        NULL,
        "multiplayer",
        {
            { "boxed",      "Boxed" },
            { "headtohead", "Head-to-Head" },
            { NULL, NULL },
        },
        "boxed"
    },
    // These change how the game plays: never in a demo (recording or
    // playing) or a network game.
    {
        "aycdoom_spawn_shotgun",
        "Multiplayer > Spawn With Shotgun",
        "Spawn With Shotgun",
        "In a local deathmatch game, the players spawn and respawn with the "
        "shotgun in hand and the shells of one picked up. It changes how "
        "the game plays, so it is off while a demo records or plays.",
        NULL,
        "multiplayer",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_keep_keys",
        "Multiplayer > Keep Keys on Death",
        "Keep Keys on Death",
        "In a local co-op game, a player who dies respawns with the keys "
        "they had. It changes how the game plays, so it is off while a "
        "demo records or plays.",
        NULL,
        "multiplayer",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_keep_weapons",
        "Multiplayer > Keep Weapons on Death",
        "Keep Weapons on Death",
        "In a local co-op game, a player who dies respawns with the weapons "
        "they had (not their ammo). It changes how the game plays, so it is "
        "off while a demo records or plays.",
        NULL,
        "multiplayer",
        OPT_OFF_ON,
        "disabled"
    },
    {
        "aycdoom_automap_peek",
        "Multiplayer > Automap Opponent Peek",
        "Automap Opponent Peek",
        "In a deathmatch game, the automap shows the other players, as it "
        "does in co-op, so that the players find their way around the "
        "level in the small views of a split screen. Never in a network "
        "game with players on other computers (the games' own netplay), "
        "where it would be cheating.",
        NULL,
        "multiplayer",
        OPT_OFF_ON,
        "disabled"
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
        "Stop recording a demo when it reaches the size of the original "
        "engine's demo buffer (128 KiB: about 15 minutes for one player, 4 "
        "for four), so that the original game plays all of it.",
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
