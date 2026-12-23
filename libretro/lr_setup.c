//
// AYCDoom - libretro port of Crispy Doom
//
// crispy-doom-setup inside the core ("Boot Into Setup" core option).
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
// local_players and local_gamemode (see src/doom/d_split.h). A new game
// started from the game's main menu sets them back to 1 and Co-operative.
//

#define SETUP_MAX_LOCAL_PLAYERS 16

static int setup_local_players = 1;
static int setup_local_gamemode = 0;
static int local_players_index;

// The game modes of a network game (multiplayer.c).
static const char *local_gamemodes[] =
{
    "Co-operative", "Deathmatch", "Deathmatch 2.0", "Deathmatch 3.0",
};

static const char *local_player_counts[SETUP_MAX_LOCAL_PLAYERS] =
{
    "1", "2", "3", "4", "5", "6", "7", "8",
    "9", "10", "11", "12", "13", "14", "15", "16",
};

static void LocalPlayersChanged(TXT_UNCAST_ARG(widget), void *user_data)
{
    setup_local_players = local_players_index + 1;
}

// The "Local players" and "Game mode" items of the Level Warp window.
static void AddLocalMultiplayer(txt_window_t *window)
{
    txt_dropdown_list_t *players;

    if (setup_local_players < 1 || setup_local_players > SETUP_MAX_LOCAL_PLAYERS)
    {
        setup_local_players = 1;
    }

    if (setup_local_gamemode < 0
     || setup_local_gamemode >= (int) arrlen(local_gamemodes))
    {
        setup_local_gamemode = 0;
    }

    local_players_index = setup_local_players - 1;

    TXT_AddWidgets(window,
                   TXT_NewSeparator("Multiplayer"),
                   TXT_NewLabel("Local players"),
                   players = TXT_NewDropdownList(&local_players_index,
                                                 local_player_counts,
                                                 SETUP_MAX_LOCAL_PLAYERS),
                   TXT_NewLabel("Game mode"),
                   TXT_NewDropdownList(&setup_local_gamemode, local_gamemodes,
                                       arrlen(local_gamemodes)),
                   NULL);

    TXT_SignalConnect(players, "changed", LocalPlayersChanged, NULL);
}

void BindMultiplayerVariables(void)
{
    char buf[15];
    int i;

    M_BindStringVariable("player_name", &net_player_name);
    M_BindIntVariable("local_players", &setup_local_players);
    M_BindIntVariable("local_gamemode", &setup_local_gamemode);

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

static char *content_iwad, *content_pwad;

// Levels found in the WADs: E1M1-E9M9, or MAP01-MAP99.
static boolean have_exmy[10][10];
static boolean have_map[100];
static boolean levels_scanned;
static boolean episode_maps;    // ExMy levels (the IWAD has no MAP01)

static int skill = -1;          // -1: from the Default Difficulty option
static int nomonsters = 0;
static int fast = 0;
static int respawn = 0;
static int warpepisode = 1;
static int warpmap = 1;
static boolean warp_requested;  // the game starts from setup's choice
static int warp_mode;           // LR_WARP_*: Level Warp, record, replay

static txt_button_t *warpbutton;

// Level Warp's time limit: the minutes each level lasts (as -timer).
static const char *time_limits[] =
{
    "None", "1 minute", "2 minutes", "3 minutes", "5 minutes",
    "10 minutes", "15 minutes", "20 minutes", "30 minutes", "45 minutes",
    "60 minutes",
};

static const int time_limit_minutes[] =
{
    0, 1, 2, 3, 5, 10, 15, 20, 30, 45, 60,
};

static int timelimit_index = 0;

// "Record a demo": as many players as a vanilla demo has, and the game
// modes of vanilla DOOM (no Deathmatch 3.0).
#define RECORD_MAX_PLAYERS 4
#define RECORD_GAMEMODES 3

static int record_players_index = 0;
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

// Skill from the Default Difficulty core option.
static int DefaultSkill(void)
{
    const char *names[] = { "itytd", "hntr", "hmp", "uv", "nightmare" };
    const char *value = LR_CoreOptionValue("aycdoom_defaultskill");
    int i;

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

// The window of Level Warp or "Record a demo": the game, its skill and
// the level (level_label) to start on.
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
                   TXT_NewLabel("Skill"),
                   TXT_NewDropdownList(&skill,
                                       !strcasecmp(iwad_name, "chex.wad")
                                       ? chex_skills : doom_skills, 5),
                   TXT_NewLabel(level_label),
                   warpbutton = TXT_NewButton2("?", LevelSelectDialog, NULL),
                   NULL);

    free(game);

    return window;
}

static void AddMonsterOptions(txt_window_t *window)
{
    TXT_AddWidgets(window,
                   TXT_NewSeparator("Monster options"),
                   TXT_NewInvertedCheckBox("Monsters enabled", &nomonsters),
                   TXT_TABLE_OVERFLOW_RIGHT,
                   TXT_NewCheckBox("Fast monsters", &fast),
                   TXT_TABLE_OVERFLOW_RIGHT,
                   TXT_NewCheckBox("Respawning monsters", &respawn),
                   TXT_TABLE_OVERFLOW_RIGHT,
                   NULL);
}

void WarpMenu(TXT_UNCAST_ARG(widget), void *user_data)
{
    txt_window_t *window = NewGameWindow("Level Warp", "Level warp");

    if (timelimit_index < 0 || timelimit_index >= (int) arrlen(time_limits))
    {
        timelimit_index = 0;
    }

    TXT_AddWidgets(window,
                   TXT_NewLabel("Time limit"),
                   TXT_NewDropdownList(&timelimit_index, time_limits,
                                       arrlen(time_limits)),
                   NULL);

    AddMonsterOptions(window);
    AddLocalMultiplayer(window);

    TXT_AddWidgets(window,
                   TXT_NewSeparator(NULL),
                   TXT_NewButton2("Launch DOOM", StartWarpGame, NULL),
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

    if (record_players_index < 0 || record_players_index >= RECORD_MAX_PLAYERS)
    {
        record_players_index = 0;
    }

    if (record_gamemode < 0 || record_gamemode >= RECORD_GAMEMODES)
    {
        record_gamemode = 0;
    }

    AddMonsterOptions(window);

    TXT_AddWidgets(window,
                   TXT_NewSeparator("Multiplayer"),
                   TXT_NewLabel("Players"),
                   TXT_NewDropdownList(&record_players_index,
                                       local_player_counts,
                                       RECORD_MAX_PLAYERS),
                   TXT_NewLabel("Game mode"),
                   TXT_NewDropdownList(&record_gamemode, local_gamemodes,
                                       RECORD_GAMEMODES),
                   TXT_NewSeparator(NULL),
                   TXT_NewButton2("Start recording", StartRecording, NULL),
                   TXT_TABLE_OVERFLOW_RIGHT,
                   NULL);

    UpdateWarpButton();
}

//
// [AYCDoom] "Replay a demo": the demo files of <system>/aycdoom/demos.
//

// What keeps a demo file from playing, read from its header; NULL if it
// may play (the game checks its version again).
static const char *DemoFileProblem(const char *path)
{
    static char problem[128];
    unsigned char header[13];
    size_t length;
    int version, episode, map;
    FILE *f = fopen(path, "rb");

    if (f == NULL)
    {
        return "The demo file could not be read.";
    }

    length = fread(header, 1, sizeof(header), f);
    fclose(f);

    if (length < sizeof(header))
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

    if (!HaveLevel(episode, map))
    {
        if (episode_maps)
        {
            M_snprintf(problem, sizeof(problem),
                       "The level of this demo, E%dM%d, is not in the game.",
                       episode, map);
        }
        else
        {
            M_snprintf(problem, sizeof(problem),
                       "The level of this demo, MAP%02d, is not in the game.",
                       map);
        }

        return problem;
    }

    return NULL;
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
        TXT_MessageBox(NULL, "No demos were found in the demos folder,\n"
                             "system/aycdoom/demos.");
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

void LR_SetupSetContent(const char *iwad, const char *pwad)
{
    free(content_iwad);
    free(content_pwad);
    content_iwad = M_StringDuplicate(iwad);
    content_pwad = pwad != NULL ? M_StringDuplicate(pwad) : NULL;
    levels_scanned = false;
    warp_requested = false;
    warp_mode = LR_WARP_LEVEL;
}

void LR_SetupStart(void)
{
    SETUP_Start();
}

// The game's command line arguments for the Level Warp window's choice.
void LR_SetupAddLaunchArgs(void (*add_arg)(const char *arg))
{
    char buf[8];

    if (!warp_requested || warp_mode != LR_WARP_LEVEL)
    {
        return;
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

    if (time_limit_minutes[timelimit_index] > 0)
    {
        M_snprintf(buf, sizeof(buf), "%d", time_limit_minutes[timelimit_index]);
        add_arg("-timer");
        add_arg(buf);
    }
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
    warp->nomonsters = nomonsters != 0;
    warp->fast = fast != 0;
    warp->respawn = respawn != 0;
    warp->timelimit = time_limit_minutes[timelimit_index];
    warp->players = record_players_index + 1;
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
