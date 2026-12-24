//
// AYCDoom - libretro port of Crispy Doom
//
// crispy-doom-setup inside the core ("Boot Into Setup" core option), and
// the setup of Heretic, Hexen and Strife.
//
// The setup program (src/setup) is built into the core without its
// gamepad and network parts: the gamepad is set up in the frontend's
// Controls menu, and network games are not available. This file provides
// what those parts and the program launcher (execute.c) offered to the
// rest of setup, among them the single player Level Warp window ("Warp to
// level" in the main menu), and the interface used by libretro.c.
//
// This file is compiled like the setup sources (see lr_setup_names.h).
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

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "doomtype.h"
#include "i_glob.h"
#include "i_joystick.h"
#include "i_system.h"
#include "m_config.h"
#include "m_controls.h"
#include "m_misc.h"
#include "net_petname.h"
#include "doom/d_englsh.h"

#include "textscreen.h"

#include "execute.h"
#include "joystick.h"
#include "mode.h"
#include "multiplayer.h"

#include "lr_private.h"

//
// joystick.c: the core binds its own copies of the gamepad variables,
// so that setup keeps them in the configuration file.
//

void BindJoystickVariables(void)
{
    I_BindJoystickVariables();
}

//
// multiplayer.c: player name and chat macros, kept in the configuration
// file.
//

static char *net_player_name;
static char *chat_macros[10];

void SetChatMacroDefaults(void)
{
    int i;
    const char *const defaults[] =
    {
        HUSTR_CHATMACRO0,
        HUSTR_CHATMACRO1,
        HUSTR_CHATMACRO2,
        HUSTR_CHATMACRO3,
        HUSTR_CHATMACRO4,
        HUSTR_CHATMACRO5,
        HUSTR_CHATMACRO6,
        HUSTR_CHATMACRO7,
        HUSTR_CHATMACRO8,
        HUSTR_CHATMACRO9,
    };

    // If the chat macros have not been set, initialize with defaults.

    for (i = 0; i < 10; ++i)
    {
        if (chat_macros[i] == NULL)
        {
            chat_macros[i] = M_StringDuplicate(defaults[i]);
        }
    }
}

void SetPlayerNameDefault(void)
{
    if (net_player_name == NULL)
    {
        net_player_name = NET_GetRandomPetName();
    }
}

//
// [AYCDoom] Local multiplayer (Level Warp): the players sharing the screen
// and the game mode of a game started there, setup's copies of the game's
// local_players and local_gamemode (see src/doom/d_split.h and
// libretro/lr_split.h). A new game started from the game's main menu
// sets them back to 1 and Co-operative. Up to 16 players in each game;
// DOOM has four game modes; Heretic and Hexen co-operative or deathmatch;
// Strife deathmatch only (as its network games), with or without items
// respawning.
//

#define SETUP_MAX_LOCAL_PLAYERS 16
#define SETUP_LOCAL_GAMEMODES \
    (gamemission == doom ? (int) arrlen(local_gamemodes) : 2)

static int setup_local_players = 1;
static int setup_local_gamemode = 0;

// Hexen: the classes of players 2 to 16 (setup's copies of the game's
// local_class2 to local_class16; player 1's is the Class item), by default
// Cleric, Mage, Fighter, Cleric... after player 1's Fighter.
#define SETUP_HEXEN_PLAYERS 16
static int setup_local_classes[SETUP_HEXEN_PLAYERS - 1] =
{
    1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0,
};

static const char *character_classes[] = { "Fighter", "Cleric", "Mage" };

// The game modes of a network game (multiplayer.c).
static const char *local_gamemodes[] =
{
    "Co-operative", "Deathmatch", "Deathmatch 2.0", "Deathmatch 3.0",
};

// Strife's (multiplayer.c: strife_gamemodes).
static const char *strife_gamemodes[] =
{
    "Normal deathmatch", "Items respawn",
};

// Hexen's "Player classes" window: a class for each of players 2 to 16,
// in two columns (players 2 to 9, then 10 to 16); for a demo recording
// (user_data: its number of players), its players, in one column.
#define CLASSES_ROWS (SETUP_HEXEN_PLAYERS / 2)

static void PlayerClassesWindow(TXT_UNCAST_ARG(widget), void *user_data)
{
    const int players = user_data != NULL ? *(const int *) user_data
                                          : SETUP_HEXEN_PLAYERS;
    const int columns = players - 1 > CLASSES_ROWS ? 2 : 1;
    const int rows = (players - 1 + columns - 1) / columns;
    txt_window_t *window;
    char label[16];
    int row, column, i;

    window = TXT_NewWindow("Player Classes");

    if (columns == 2)
    {
        TXT_SetTableColumns(window, 5);
        TXT_SetColumnWidths(window, 10, 8, 2, 10, 8);
    }
    else
    {
        TXT_SetTableColumns(window, 2);
        TXT_SetColumnWidths(window, 10, 8);
    }

    for (row = 0; row < rows; row++)
    {
        for (column = 0; column < columns; column++)
        {
            i = column * rows + row;

            if (column > 0)
            {
                TXT_AddWidget(window, TXT_NewStrut(2, 1));
            }

            if (i >= players - 1)
            {
                TXT_AddWidget(window, TXT_TABLE_EMPTY);
                TXT_AddWidget(window, TXT_TABLE_EMPTY);
                continue;
            }

            if (setup_local_classes[i] < 0
             || setup_local_classes[i] >= (int) arrlen(character_classes))
            {
                setup_local_classes[i] = 0;
            }

            M_snprintf(label, sizeof(label), "Player %d", i + 2);
            TXT_AddWidgets(window,
                           TXT_NewLabel(label),
                           TXT_NewDropdownList(&setup_local_classes[i],
                                               character_classes,
                                               arrlen(character_classes)),
                           NULL);
        }
    }
}

// The "Local players" (a number field, a spin control) and
// "Game mode" items of the Level Warp window (Hexen: and the classes of
// players 2 to 16).
static void AddLocalMultiplayer(txt_window_t *window)
{
    if (setup_local_players < 1 || setup_local_players > SETUP_MAX_LOCAL_PLAYERS)
    {
        setup_local_players = 1;
    }

    if (setup_local_gamemode < 0
     || setup_local_gamemode >= SETUP_LOCAL_GAMEMODES)
    {
        setup_local_gamemode = 0;
    }

    TXT_AddWidgets(window,
                   TXT_NewSeparator("Multiplayer"),
                   TXT_NewLabel("Local players"),
                   TXT_NewHorizBox(TXT_NewSpinControl(&setup_local_players,
                                                      1,
                                                      SETUP_MAX_LOCAL_PLAYERS),
                                   TXT_NewLabel(""),
                                   NULL),
                   TXT_NewLabel("Game mode"),
                   TXT_NewDropdownList(&setup_local_gamemode,
                                       gamemission == strife ? strife_gamemodes
                                                             : local_gamemodes,
                                       SETUP_LOCAL_GAMEMODES),
                   NULL);

    if (gamemission == hexen)
    {
        TXT_AddWidgets(window,
                       TXT_NewButton2("Player classes", PlayerClassesWindow,
                                      NULL),
                       TXT_TABLE_OVERFLOW_RIGHT,
                       NULL);
    }
}

void BindMultiplayerVariables(void)
{
    char buf[15];
    int i;

    M_BindStringVariable("player_name", &net_player_name);
    M_BindIntVariable("local_players", &setup_local_players);
    M_BindIntVariable("local_gamemode", &setup_local_gamemode);

    // (Hexen's alone: saved in its own configuration file only)
    if (gamemission == hexen)
    {
        for (i = 0; i < SETUP_HEXEN_PLAYERS - 1; i++)
        {
            M_snprintf(buf, sizeof(buf), "local_class%i", i + 2);
            M_BindIntVariable(buf, &setup_local_classes[i]);
        }
    }

    for (i = 0; i < 10; ++i)
    {
        M_snprintf(buf, sizeof(buf), "chatmacro%i", i);
        M_BindStringVariable(buf, &chat_macros[i]);
    }

    M_BindChatControls(4);
    key_multi_msgplayer[0] = 'g';
    key_multi_msgplayer[1] = 'i';
    key_multi_msgplayer[2] = 'b';
    key_multi_msgplayer[3] = 'r';
}

//
// multiplayer.c: the Level Warp window. The game is the content the core
// was started with; the window offers the levels found in its WADs (the
// game warps to any level whose lump exists).
//

static const char *doom_skills[] =
{
    "I'm too young to die.", "Hey, not too rough.", "Hurt me plenty.",
    "Ultra-Violence.", "NIGHTMARE!",
};

static const char *chex_skills[] =
{
    "Easy does it", "Not so sticky", "Gobs of goo", "Extreme ooze",
    "SUPER SLIMEY!"
};

static const char *heretic_skills[] =
{
    "Thou needeth a wet-nurse", "Yellowbellies-R-us", "Bringest them oneth",
    "Thou art a smite-meister", "Black plague possesses thee"
};

static const char *hexen_fighter_skills[] =
{
    "Squire", "Knight", "Warrior", "Berserker", "Titan"
};

static const char *hexen_cleric_skills[] =
{
    "Altar boy", "Acolyte", "Priest", "Cardinal", "Pope"
};

static const char *hexen_mage_skills[] =
{
    "Apprentice", "Enchanter", "Sorceror", "Warlock", "Archimage"
};

static const char *strife_skills[] =
{
    "Training", "Rookie", "Veteran", "Elite", "Bloodbath"
};

static char content_game[16] = "doom";
static char *content_iwad, *content_pwad;

// Levels found in the WADs: E1M1-E9M9, or MAP01-MAP99.
static boolean have_exmy[10][10];
static boolean have_map[100];
static boolean levels_scanned;
static boolean episode_maps;    // ExMy levels (the IWAD has no MAP01)

static int skill = -1;          // -1: from the Default Difficulty option
static int character_class = 0; // Hexen
static int nomonsters = 0;
static int fast = 0;
static int respawn = 0;
static int warpepisode = 1;
static int warpmap = 1;
static boolean warp_requested;  // the game starts from setup's choice
static int warp_mode;           // LR_WARP_*: Level Warp, record, replay

static txt_button_t *warpbutton;
static txt_dropdown_list_t *skillbutton;
static boolean levels_chosen;   // a level was chosen once (Strife: MAP02)

// Level Warp's time limit: the minutes each level lasts (DOOM: as -timer),
// 0 for none; its frag limit: the frags a player reaches to end the level
// in deathmatch, 0 for none; Strife's exit lock: the minutes its
// deathmatch levels keep their exits shut (Strife's -timer).
#define MAX_TIME_LIMIT 999
#define MAX_FRAG_LIMIT 999

static int timelimit_minutes = 0;
static int fraglimit_frags = 0;
static int exitlock_minutes = 0;

// "Record a demo": as many players as a vanilla demo has (DOOM and
// Heretic 4, Hexen and Strife 8), and the game modes of the original's
// network games (DOOM: no Deathmatch 3.0; Heretic and Hexen:
// Co-operative or Deathmatch; Strife: Normal deathmatch or Items respawn,
// a single player's demo is single player).
#define RECORD_MAX_PLAYERS \
    (gamemission == doom || gamemission == heretic ? 4 : 8)
#define RECORD_GAMEMODES (gamemission == doom ? 3 : 2)

static int record_players = 1;
static int record_gamemode = 0;

// "Replay a demo": the demo files found, and the one chosen.
static char **demo_files;
static int num_demo_files;
static char *replay_path;

static unsigned int ReadLong(const unsigned char *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned int) p[3] << 24);
}

// Notes the level lumps of a WAD file (E1M1, MAP01...).
static void ScanWADLevels(const char *path, boolean is_iwad)
{
    unsigned char header[12], entry[16];
    unsigned int numlumps, i;
    FILE *f;

    if (path == NULL || (f = fopen(path, "rb")) == NULL)
    {
        return;
    }

    if (fread(header, 1, sizeof(header), f) != sizeof(header)
     || (memcmp(header, "IWAD", 4) && memcmp(header, "PWAD", 4))
     || fseek(f, (long) ReadLong(header + 8), SEEK_SET) != 0)
    {
        fclose(f);
        return;
    }

    numlumps = ReadLong(header + 4);

    for (i = 0; i < numlumps && fread(entry, 1, sizeof(entry), f) == sizeof(entry); ++i)
    {
        char name[9];
        int j;

        for (j = 0; j < 8; ++j)
        {
            name[j] = (char) toupper(entry[8 + j]);
        }

        name[8] = '\0';

        if (name[0] == 'E' && isdigit((unsigned char) name[1]) && name[1] != '0'
         && name[2] == 'M' && isdigit((unsigned char) name[3]) && name[3] != '0'
         && name[4] == '\0')
        {
            have_exmy[name[1] - '0'][name[3] - '0'] = true;
        }
        else if (!strncmp(name, "MAP", 3) && isdigit((unsigned char) name[3])
              && isdigit((unsigned char) name[4]) && name[5] == '\0')
        {
            const int map = (name[3] - '0') * 10 + (name[4] - '0');

            if (map > 0)
            {
                have_map[map] = true;

                if (is_iwad && map == 1)
                {
                    episode_maps = false;
                }
            }
        }
    }

    fclose(f);
}

static boolean HaveLevel(int episode, int map)
{
    if (episode_maps)
    {
        return episode >= 1 && episode <= 9 && map >= 1 && map <= 9
            && have_exmy[episode][map];
    }

    return map >= 1 && map <= 99 && have_map[map];
}

static void ScanLevels(void)
{
    int e, m;

    if (levels_scanned)
    {
        return;
    }

    levels_scanned = true;
    episode_maps = true;
    ScanWADLevels(content_iwad, true);
    ScanWADLevels(content_pwad, false);

    // DOOM's levels are those of its IWAD; Heretic's are ExMy, Hexen's and
    // Strife's MAPxx.
    if (gamemission == heretic)
    {
        episode_maps = true;
    }
    else if (gamemission == hexen || gamemission == strife)
    {
        episode_maps = false;
    }

    // Strife's new games start on MAP02 (MAP01 is the demo's).
    if (!levels_chosen)
    {
        levels_chosen = true;

        if (gamemission == strife && warpmap == 1 && HaveLevel(1, 2))
        {
            warpmap = 2;
        }
    }

    // Start on the first level (E1M1 or MAP01 normally).
    if (!HaveLevel(warpepisode, warpmap))
    {
        for (e = 1; e <= (episode_maps ? 9 : 1); ++e)
        {
            for (m = 1; m <= (episode_maps ? 9 : 99); ++m)
            {
                if (HaveLevel(e, m))
                {
                    warpepisode = e;
                    warpmap = m;
                    return;
                }
            }
        }
    }
}

// Skill from the Default Difficulty core option (DOOM's; the other games
// start on the third skill, as their own Default Skill does).
static int DefaultSkill(void)
{
    const char *names[] = { "itytd", "hntr", "hmp", "uv", "nightmare" };
    const char *value = LR_CoreOptionValue("aycdoom_defaultskill");
    int i;

    if (gamemission != doom)
    {
        return 2;
    }

    for (i = 0; i < 5; ++i)
    {
        if (!strcmp(value, names[i]))
        {
            return i;
        }
    }

    return 2;
}

static void UpdateWarpButton(void)
{
    char buf[10];

    if (!HaveLevel(warpepisode, warpmap))
    {
        M_StringCopy(buf, "-", sizeof(buf));
    }
    else if (episode_maps)
    {
        M_snprintf(buf, sizeof(buf), "E%iM%i", warpepisode, warpmap);
    }
    else
    {
        M_snprintf(buf, sizeof(buf), "MAP%02i", warpmap);
    }

    TXT_SetButtonLabel(warpbutton, buf);
}

static void SetWarp(TXT_UNCAST_ARG(widget), void *val)
{
    const int l = (int) (intptr_t) val;

    warpepisode = l / 100;
    warpmap = l % 100;

    UpdateWarpButton();
}

static void CloseLevelSelectDialog(TXT_UNCAST_ARG(button), TXT_UNCAST_ARG(window))
{
    TXT_CAST_ARG(txt_window_t, window);

    TXT_CloseWindow(window);
}

static void AddLevelButton(txt_window_t *window, int episode, int map)
{
    txt_button_t *button;
    char buf[10];

    if (!HaveLevel(episode, map))
    {
        TXT_AddWidget(window, NULL);
        return;
    }

    if (episode_maps)
    {
        M_snprintf(buf, sizeof(buf), " E%dM%d ", episode, map);
    }
    else
    {
        M_snprintf(buf, sizeof(buf), " MAP%02d ", map);
    }

    button = TXT_NewButton(buf);
    TXT_SignalConnect(button, "pressed", SetWarp,
                      (void *) (intptr_t) (episode * 100 + map));
    TXT_SignalConnect(button, "pressed", CloseLevelSelectDialog, window);
    TXT_AddWidget(window, button);

    if (warpepisode == episode && warpmap == map)
    {
        TXT_SelectWidget(window, button);
    }
}

static void LevelSelectDialog(TXT_UNCAST_ARG(widget), TXT_UNCAST_ARG(user_data))
{
    txt_window_t *window;
    int columns = 1;
    int x, y;

    window = TXT_NewWindow("Select level");

    // One column per episode, or per ten maps (up to MAP60, as in
    // Chocolate Doom's setup).
    for (x = 1; x <= 9; ++x)
    {
        for (y = 1; y <= (episode_maps ? 9 : 10); ++y)
        {
            if (episode_maps ? HaveLevel(x, y)
                             : x <= 6 && HaveLevel(1, (x - 1) * 10 + y))
            {
                columns = x;
            }
        }
    }

    TXT_SetTableColumns(window, columns);

    for (y = 1; y <= (episode_maps ? 9 : 10); ++y)
    {
        for (x = 1; x <= columns; ++x)
        {
            if (episode_maps)
            {
                AddLevelButton(window, x, y);
            }
            else
            {
                AddLevelButton(window, 1, (x - 1) * 10 + y);
            }
        }
    }
}

static void StartWarpGame(TXT_UNCAST_ARG(widget), TXT_UNCAST_ARG(unused))
{
    if (!HaveLevel(warpepisode, warpmap))
    {
        TXT_MessageBox(NULL, "No level to warp to was found.");
        return;
    }

    warp_requested = true;
    warp_mode = LR_WARP_LEVEL;
    SETUP_Launch();
}

// The names of the skills of the game (Hexen: of the class).
static const char **SkillNames(void)
{
    switch (gamemission)
    {
        case heretic:
            return heretic_skills;

        case hexen:
            return character_class == 1 ? hexen_cleric_skills
                 : character_class == 2 ? hexen_mage_skills
                 : hexen_fighter_skills;

        case strife:
            return strife_skills;

        default:
            return !strcasecmp(M_BaseName(content_iwad), "chex.wad")
                 ? chex_skills : doom_skills;
    }
}

static void UpdateSkillButton(TXT_UNCAST_ARG(widget), TXT_UNCAST_ARG(unused))
{
    skillbutton->values = SkillNames();
}

// The window of Level Warp or "Record a demo": the game, its skill (and
// Hexen's class) and the level (level_label) to start on.
static txt_window_t *NewGameWindow(const char *title, const char *level_label)
{
    txt_window_t *window;
    const char *iwad_name = M_BaseName(content_iwad);
    char *game;

    ScanLevels();

    if (skill < 0)
    {
        skill = DefaultSkill();
    }

    if (content_pwad != NULL)
    {
        game = M_StringJoin(iwad_name, " + ", M_BaseName(content_pwad), NULL);
    }
    else
    {
        game = M_StringDuplicate(iwad_name);
    }

    window = TXT_NewWindow(title);

    TXT_SetTableColumns(window, 2);
    TXT_SetColumnWidths(window, 14, 6);

    // The window's own key bar (ESC=Close, ENTER=Select): the button that
    // starts the game is an item rather than F10, so that a gamepad
    // reaches it.

    TXT_AddWidgets(window,
                   TXT_NewLabel("Game"),
                   TXT_NewLabel(game),
                   NULL);

    if (character_class < 0 || character_class >= (int) arrlen(character_classes))
    {
        character_class = 0;
    }

    if (gamemission == hexen)
    {
        txt_dropdown_list_t *classbutton;

        classbutton = TXT_NewDropdownList(&character_class, character_classes,
                                          arrlen(character_classes));
        TXT_SignalConnect(classbutton, "changed", UpdateSkillButton, NULL);
        TXT_AddWidgets(window,
                       TXT_NewLabel("Class"),
                       classbutton,
                       NULL);
    }

    TXT_AddWidgets(window,
                   TXT_NewLabel("Skill"),
                   skillbutton = TXT_NewDropdownList(&skill, SkillNames(), 5),
                   TXT_NewLabel(level_label),
                   warpbutton = TXT_NewButton2("?", LevelSelectDialog, NULL),
                   NULL);

    free(game);

    return window;
}

// The monster options (with_fast: and "Fast monsters", which Heretic's
// and Hexen's demos leave out: the originals have no such option).
static void AddMonsterOptions(txt_window_t *window, boolean with_fast)
{
    TXT_AddWidgets(window,
                   TXT_NewSeparator("Monster options"),
                   TXT_NewInvertedCheckBox("Monsters enabled", &nomonsters),
                   TXT_TABLE_OVERFLOW_RIGHT,
                   NULL);

    if (with_fast)
    {
        TXT_AddWidgets(window,
                       TXT_NewCheckBox("Fast monsters", &fast),
                       TXT_TABLE_OVERFLOW_RIGHT,
                       NULL);
    }

    TXT_AddWidgets(window,
                   TXT_NewCheckBox("Respawning monsters", &respawn),
                   TXT_TABLE_OVERFLOW_RIGHT,
                   NULL);
}

// The original records Fast monsters in its demos (DOOM, Strife).
static boolean DemosHaveFastMonsters(void)
{
    return gamemission != heretic && gamemission != hexen;
}

// The Level Warp window's button that starts the game.
static const char *LaunchLabel(void)
{
    switch (gamemission)
    {
        case heretic:
            return "Launch Heretic";

        case hexen:
            return "Launch Hexen";

        case strife:
            return "Launch STRIFE";

        default:
            return "Launch DOOM";
    }
}

void WarpMenu(TXT_UNCAST_ARG(widget), void *user_data)
{
    txt_window_t *window = NewGameWindow("Level Warp", "Level warp");

    if (timelimit_minutes < 0 || timelimit_minutes > MAX_TIME_LIMIT)
    {
        timelimit_minutes = 0;
    }

    if (fraglimit_frags < 0 || fraglimit_frags > MAX_FRAG_LIMIT)
    {
        fraglimit_frags = 0;
    }

    if (exitlock_minutes < 0 || exitlock_minutes > MAX_TIME_LIMIT)
    {
        exitlock_minutes = 0;
    }

    // The time and frag limits (number fields), and Strife's exit lock.
    TXT_AddWidgets(window,
                   TXT_NewLabel("Time limit"),
                   TXT_NewHorizBox(TXT_NewSpinControl(&timelimit_minutes,
                                                      0, MAX_TIME_LIMIT),
                                   TXT_NewLabel(" minutes"),
                                   NULL),
                   TXT_NewLabel("Frag limit"),
                   TXT_NewHorizBox(TXT_NewSpinControl(&fraglimit_frags,
                                                      0, MAX_FRAG_LIMIT),
                                   TXT_NewLabel(" frags"),
                                   NULL),
                   NULL);

    if (gamemission == strife)
    {
        TXT_AddWidgets(window,
                       TXT_NewLabel("Exit lock"),
                       TXT_NewHorizBox(TXT_NewSpinControl(&exitlock_minutes,
                                                          0, MAX_TIME_LIMIT),
                                       TXT_NewLabel(" minutes"),
                                       NULL),
                       NULL);
    }

    AddMonsterOptions(window, true);

    // Local multiplayer (Strife: deathmatch).
    AddLocalMultiplayer(window);

    TXT_AddWidgets(window,
                   TXT_NewSeparator(NULL),
                   TXT_NewButton2(LaunchLabel(), StartWarpGame, NULL),
                   TXT_TABLE_OVERFLOW_RIGHT,
                   NULL);

    UpdateWarpButton();
}

//
// [AYCDoom] "Record a demo": a vanilla demo of a new game, in
// <system>/aycdoom/demos (libretro.c names it, g_game.c records it).
//

static void StartRecording(TXT_UNCAST_ARG(widget), TXT_UNCAST_ARG(unused))
{
    if (!HaveLevel(warpepisode, warpmap))
    {
        TXT_MessageBox(NULL, "No level to record a demo on was found.");
        return;
    }

    if (LR_GetDemosDir() == NULL)
    {
        TXT_MessageBox(NULL, "RetroArch has no system folder for the "
                             "demos to go in.");
        return;
    }

    warp_requested = true;
    warp_mode = LR_WARP_RECORD;
    SETUP_Launch();
}

void RecordDemoMenu(TXT_UNCAST_ARG(widget), void *user_data)
{
    txt_window_t *window = NewGameWindow("Record a Demo", "Level");

    if (record_players < 1 || record_players > RECORD_MAX_PLAYERS)
    {
        record_players = 1;
    }

    if (record_gamemode < 0 || record_gamemode >= RECORD_GAMEMODES)
    {
        record_gamemode = 0;
    }

    AddMonsterOptions(window, DemosHaveFastMonsters());

    TXT_AddWidgets(window,
                   TXT_NewSeparator("Multiplayer"),
                   TXT_NewLabel("Players"),
                   TXT_NewHorizBox(TXT_NewSpinControl(&record_players, 1,
                                                      RECORD_MAX_PLAYERS),
                                   TXT_NewLabel(""),
                                   NULL),
                   TXT_NewLabel("Game mode"),
                   TXT_NewDropdownList(&record_gamemode,
                                       gamemission == strife ? strife_gamemodes
                                                             : local_gamemodes,
                                       RECORD_GAMEMODES),
                   NULL);

    // Hexen: the classes of players 2 to 8 (those a demo can have), as
    // Level Warp's.
    if (gamemission == hexen)
    {
        static int record_class_players;

        record_class_players = RECORD_MAX_PLAYERS;
        TXT_AddWidgets(window,
                       TXT_NewButton2("Player classes", PlayerClassesWindow,
                                      &record_class_players),
                       TXT_TABLE_OVERFLOW_RIGHT,
                       NULL);
    }

    TXT_AddWidgets(window,
                   TXT_NewSeparator(NULL),
                   TXT_NewButton2("Start recording", StartRecording, NULL),
                   TXT_TABLE_OVERFLOW_RIGHT,
                   NULL);

    UpdateWarpButton();
}

//
// [AYCDoom] "Replay a demo": the demo files of <system>/aycdoom/demos.
//

// The level of a demo is in the game; else the problem, in problem.
static const char *DemoLevelProblem(char *problem, size_t size,
                                    int episode, int map)
{
    if (HaveLevel(episode, map))
    {
        return NULL;
    }

    if (episode_maps)
    {
        M_snprintf(problem, size,
                   "The level of this demo, E%dM%d, is not in the game.",
                   episode, map);
    }
    else
    {
        M_snprintf(problem, size,
                   "The level of this demo, MAP%02d, is not in the game.",
                   map);
    }

    return problem;
}

// Heretic, Hexen and Strife: what keeps a demo file of the game from
// playing, read from its header (length bytes of it read). Heretic's and
// Hexen's demos have no version: the skill, episode and level, then the
// players (Hexen: and their classes). Strife's start with its version,
// 101 for v1.1 and later.
static const char *RavenStrifeDemoProblem(char *problem, size_t size,
                                          const unsigned char *header,
                                          size_t length)
{
    switch (gamemission)
    {
        case heretic:
            // skill, episode, map, players 1 to 4
            if (length < 7)
            {
                return "This file is too short to be a demo.";
            }

            if (header[0] > 4 || header[3] == 0)
            {
                return "This is not a demo of Heretic.";
            }

            return DemoLevelProblem(problem, size, header[1], header[2]);

        case hexen:
            // skill, episode, map, then each player and their class (4
            // players in the Hexen demo, 8 in the full game)
            if (length < 3 + 2 * 4)
            {
                return "This file is too short to be a demo.";
            }

            if (header[0] > 4 || header[3] == 0 || header[4] > 2)
            {
                return "This is not a demo of Hexen.";
            }

            return DemoLevelProblem(problem, size, 1, header[2]);

        default:
            // version, skill, map, deathmatch, the monster options, the
            // player recording it, players 1 to 8
            if (length < 1 + 7 + 8)
            {
                return "This file is too short to be a demo.";
            }

            if (header[0] != 101)
            {
                M_snprintf(problem, size,
                           header[0] == 100
                           ? "This demo is from Strife v1.0, the game\n"
                             "plays those of v1.1 and later."
                           : "This is not a demo of Strife v1.1 or later\n"
                             "(version %d), which the game plays.",
                           header[0]);
                return problem;
            }

            if (header[1] > 4)
            {
                return "This is not a demo of Strife.";
            }

            return DemoLevelProblem(problem, size, 1, header[2]);
    }
}

// What keeps a demo file from playing, read from its header; NULL if it
// may play (the game checks its version again).
static const char *DemoFileProblem(const char *path)
{
    static char problem[128];
    unsigned char header[1 + 7 + 8];
    size_t length;
    int version, episode, map;
    FILE *f = fopen(path, "rb");

    if (f == NULL)
    {
        return "The demo file could not be read.";
    }

    length = fread(header, 1, sizeof(header), f);
    fclose(f);

    if (gamemission != doom)
    {
        return RavenStrifeDemoProblem(problem, sizeof(problem),
                                      header, length);
    }

    if (length < 13)
    {
        return "This file is too short to be a demo.";
    }

    version = header[0];

    // The game plays the demos of DOOM v1.9 (109) and those of the Doom
    // v1.91 format (111), as Crispy Doom does. Older ones (v1.0 to v1.2:
    // the skill first, 0 to 4; v1.4 to v1.8: 104 to 108) play differently.
    if (version == 109 || version == 111)
    {
        episode = header[2];
        map = header[3];
    }
    else if (version <= 4 || (version >= 104 && version <= 108))
    {
        M_snprintf(problem, sizeof(problem),
                   "This demo is from an older version of DOOM (%s),\n"
                   "the game plays those of v1.9.",
                   version <= 4 ? "v1.0 to v1.2" :
                   version == 106 ? "v1.666" :
                   version == 104 ? "v1.4" : version == 105 ? "v1.5" :
                   version == 107 ? "v1.7" : "v1.8");
        return problem;
    }
    else
    {
        M_snprintf(problem, sizeof(problem),
                   "This is not a demo of DOOM v1.9 (version %d),\n"
                   "which the game plays.", version);
        return problem;
    }

    return DemoLevelProblem(problem, sizeof(problem), episode, map);
}

static void StartReplay(TXT_UNCAST_ARG(widget), void *user_data)
{
    const int i = (int) (intptr_t) user_data;
    const char *problem;

    if (i < 0 || i >= num_demo_files)
    {
        return;
    }

    problem = DemoFileProblem(demo_files[i]);

    if (problem != NULL)
    {
        TXT_MessageBox(NULL, "%s", problem);
        return;
    }

    free(replay_path);
    replay_path = M_StringDuplicate(demo_files[i]);
    warp_requested = true;
    warp_mode = LR_WARP_REPLAY;
    SETUP_Launch();
}

static void FreeDemoFiles(void)
{
    int i;

    for (i = 0; i < num_demo_files; ++i)
    {
        free(demo_files[i]);
    }

    free(demo_files);
    demo_files = NULL;
    num_demo_files = 0;
}

// The .lmp files of the demos folder, sorted by name.
static void FindDemoFiles(void)
{
    const char *dir = LR_GetDemosDir();
    glob_t *glob;
    const char *path;

    FreeDemoFiles();

    if (dir == NULL || (glob = I_StartGlob(dir, "*.lmp",
                                           GLOB_FLAG_NOCASE
                                           | GLOB_FLAG_SORTED)) == NULL)
    {
        return;
    }

    while ((path = I_NextGlob(glob)) != NULL)
    {
        demo_files = I_Realloc(demo_files,
                               (num_demo_files + 1) * sizeof(*demo_files));
        demo_files[num_demo_files++] = M_StringDuplicate(path);
    }

    I_EndGlob(glob);
}

void ReplayDemoMenu(TXT_UNCAST_ARG(widget), void *user_data)
{
    txt_window_t *window;
    txt_table_t *list;
    int i;

    ScanLevels();
    FindDemoFiles();

    if (num_demo_files == 0)
    {
        if (gamemission == doom)
        {
            TXT_MessageBox(NULL, "No demos were found in the demos folder,\n"
                                 "system/aycdoom/demos.");
        }
        else
        {
            TXT_MessageBox(NULL, "No demos were found in the demos folder,\n"
                                 "system/aycdoom/demos/%s.", content_game);
        }
        return;
    }

    window = TXT_NewWindow("Replay a Demo");
    list = TXT_NewTable(1);

    for (i = 0; i < num_demo_files; ++i)
    {
        TXT_AddWidget(list, TXT_NewButton2(M_BaseName(demo_files[i]),
                                           StartReplay,
                                           (void *) (intptr_t) i));
    }

    TXT_AddWidget(window, TXT_NewScrollPane(0, 12, list));
}

//
// execute.c: a libretro core does not start other programs.
//

boolean OpenFolder(const char *path)
{
    (void) path;
    return false;
}

//
// Interface to libretro.c
//

void LR_SetupSetContent(const char *game, const char *iwad, const char *pwad)
{
    if (strcmp(content_game, game))
    {
        // Another game: its own levels, skills and class.
        M_StringCopy(content_game, game, sizeof(content_game));
        warpepisode = 1;
        warpmap = 1;
        levels_chosen = false;
    }

    free(content_iwad);
    free(content_pwad);
    content_iwad = M_StringDuplicate(iwad);
    content_pwad = pwad != NULL ? M_StringDuplicate(pwad) : NULL;
    levels_scanned = false;
    warp_requested = false;
    warp_mode = LR_WARP_LEVEL;
}

const char *LR_SetupGameName(void)
{
    return content_game;
}

void LR_SetupStart(void)
{
    SETUP_Start();
}

// The game's command line arguments for the Level Warp window's choice
// (DOOM: as Chocolate Doom's setup starts the game).
boolean LR_SetupAddLaunchArgs(void (*add_arg)(const char *arg))
{
    char buf[8];

    if (!warp_requested || warp_mode != LR_WARP_LEVEL || gamemission != doom)
    {
        return false;
    }

    M_snprintf(buf, sizeof(buf), "%d", skill + 1);
    add_arg("-skill");
    add_arg(buf);

    add_arg("-warp");

    if (episode_maps)
    {
        M_snprintf(buf, sizeof(buf), "%d", warpepisode);
        add_arg(buf);
    }

    M_snprintf(buf, sizeof(buf), "%d", warpmap);
    add_arg(buf);

    if (nomonsters)
    {
        add_arg("-nomonsters");
    }

    if (fast)
    {
        add_arg("-fast");
    }

    if (respawn)
    {
        add_arg("-respawn");
    }

    if (timelimit_minutes > 0)
    {
        M_snprintf(buf, sizeof(buf), "%d", timelimit_minutes);
        add_arg("-timer");
        add_arg(buf);
    }

    // (AYCDoom's own: no vanilla DOOM has it)
    if (fraglimit_frags > 0)
    {
        M_snprintf(buf, sizeof(buf), "%d", fraglimit_frags);
        add_arg("-fraglimit");
        add_arg(buf);
    }

    return true;
}

// The Level Warp window's choice, if the game is to start from it.
boolean LR_SetupGetWarp(lr_warp_t *warp)
{
    if (!warp_requested)
    {
        return false;
    }

    warp->mode = warp_mode;
    warp->skill = skill >= 0 ? skill : DefaultSkill();
    warp->episode = episode_maps ? warpepisode : 1;
    warp->map = warpmap;
    warp->player_class = character_class;
    warp->nomonsters = nomonsters != 0;
    warp->fast = fast != 0
              && (warp_mode != LR_WARP_RECORD || DemosHaveFastMonsters());
    warp->respawn = respawn != 0;
    warp->timelimit = timelimit_minutes;
    warp->fraglimit = fraglimit_frags;
    warp->exitlock = gamemission == strife ? exitlock_minutes : 0;
    warp->players = record_players;
    warp->gamemode = record_gamemode;
    warp->demo = replay_path;

    return true;
}

int LR_SetupRunFrame(void)
{
    switch (SETUP_RunFrame())
    {
        case SETUP_LAUNCH:
            return LR_SETUP_LAUNCH;

        case SETUP_QUIT:
            return LR_SETUP_QUIT;

        default:
            return LR_SETUP_RUNNING;
    }
}

void LR_SetupShutdown(void)
{
    SETUP_Shutdown();
}
