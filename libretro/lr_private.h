//
// AYCDoom - libretro port of Crispy Doom
//
// Internal interface shared by the libretro glue files.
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

#ifndef AYCDOOM_LR_PRIVATE_H
#define AYCDOOM_LR_PRIVATE_H

#include <stddef.h>
#include <stdint.h>

#include "libretro.h"
#include "doomtype.h"

// ---------------------------------------------------------------------
// libretro.c
// ---------------------------------------------------------------------

extern retro_environment_t lr_environ_cb;

void LR_Log(enum retro_log_level level, const char *fmt, ...) PRINTF_ATTR(2, 3);

// Show a short on-screen notification through the frontend.
void LR_ShowMessage(const char *msg, unsigned frames);

// Called by I_Error (after the exit functions ran): reports the error
// and unwinds back to the libretro entry point that was running.
void LR_FatalError(const char *msg) NORETURN;

// Called by I_Quit (after the exit functions ran): asks the frontend to
// close the content and unwinds back to the libretro entry point.
void LR_QuitRequested(void) NORETURN;

// Quit after letting the given amount of time pass with the game frozen
// (used to let the "quit" sound effect play, as vanilla Doom does).
void LR_ScheduleQuit(int ms);

// Runs the Crispy Doom exit functions once (src/i_system.c).
void I_RunExitFuncs(boolean on_error);

// Hooks called from the Crispy Doom sources (src/doom/d_main.c):
// apply the core options over the loaded configuration file, and
// choose the savegame folder.
void LR_ApplyCoreOptions(void);
char *LR_GetSaveGameDir(const char *iwadname);

// The DEHACKED patch next to the loaded WAD (or NULL): D_DoomMain() loads
// it after the DEHACKED lumps of the WADs.
const char *LR_GetContentDeh(void);

// The folder of the skins of the Doom games (or NULL): D_DoomMain() passes
// it to R_InitSkins().
const char *LR_GetSkinsDir(void);

// The value of a core option (its default if the frontend has none), and
// its default value.
const char *LR_CoreOptionValue(const char *key);
const char *LR_CoreOptionDefault(const char *key);

// Implemented in the Crispy Doom sources for the libretro build.
void S_RestartSoundDevices(void);                       // s_sound.c
void M_CrispySetVideoMode(int hires, int widescreen,
                          int aspect_ratio_correct);    // m_crispy.c
void M_CrispySetSmoothLighting(int smoothlight);        // m_crispy.c
void M_CrispyResetLook(void);                           // m_crispy.c
void M_CrispyLRArmHook(void);                           // m_crispy.c
void M_LibretroRestart(void);                           // m_menu.c
void M_LibretroStopGame(void);                          // m_menu.c
extern boolean shorttics_turning;                       // g_game.c
extern boolean quickturn_enabled;                       // g_game.c
extern int quickturn_window;                            // g_game.c
extern boolean always_run_sr50;                         // g_game.c
void G_SetGameParms(boolean respawn, boolean fast,
                    boolean nomonsters);                // g_game.c
void G_TurnTap(int playernum, int dir, boolean strafing); // g_game.c
void G_StickTurnTap(int playernum, int *side, int turn,
                    boolean strafing);                     // g_game.c
void G_Turn180(int playernum);                          // g_game.c
void S_LibretroStopSounds(void);                        // s_sound.c

// What setup starts the game with (lr_setup.c): Level Warp, "Record a
// demo" or "Replay a demo".
enum
{
    LR_WARP_LEVEL,
    LR_WARP_RECORD,
    LR_WARP_REPLAY,
};

typedef struct
{
    int mode;           // LR_WARP_*
    int skill;          // 0 to 4
    int episode;        // 1 for MAPxx levels
    int map;
    int player_class;   // Hexen: 0 Fighter, 1 Cleric, 2 Mage
    boolean nomonsters;
    boolean fast;
    boolean respawn;
    int timelimit;      // Level Warp: minutes a level lasts, 0: no limit
    int fraglimit;      // Level Warp: frags that end a deathmatch level
    int exitlock;       // Level Warp: Strife's -timer, 0: none
    int players;        // Record a demo: 1 to 4 (Level Warp: the
    int gamemode;       // configuration's local_players, local_gamemode)
    const char *demo;   // Replay a demo: the file
} lr_warp_t;

// The demos folder, <system>/aycdoom/demos (or NULL with no system
// folder), and the name of a new demo in it, without ".lmp":
// [WAD]-[date_time]-[N]P (libretro.c). The folder is made if needed.
const char *LR_GetDemosDir(void);
char *LR_NewDemoName(int numplayers);

// Heretic, Hexen and Strife (libretro.c): a demo file read whole into the
// zone (NULL: unreadable, *length -1, or empty, 0); whether the footer
// after a demo's end marker has a parameter in its CMDLINE lump; a toast
// for what the original would not play back the same, once per demo.
byte *LR_ReadDemoFile(const char *path, int *length);
boolean LR_DemoFooterHasParm(const byte *footer, int length,
                             const char *parm);
void LR_DemoWarningsReset(void);
void LR_DemoNotVanilla(const char *demoname, const char *what);
void LR_DemoRecordingToast(const char *demoname);

// Setup's demos (g_game.c).
void G_LibretroRecordDemo(int skill, int episode, int map, int numplayers,
                          int gamemode);
void G_LibretroPlayDemo(const char *path);
// (G_LibretroDemoEnded() and the others: d_split.h)

// A reset with "Boot Into Setup" on: setup runs again in front of the
// game (d_main.c).
void D_LibretroEnterSetup(void);    // stops the game, saves its settings
void D_LibretroReloadConfig(void);  // the game's settings again
void D_LibretroLeaveSetup(const lr_warp_t *warp);  // warp, or NULL: title

// Shown when a Crispness menu item is owned by the core options.
void LR_CoreOptionHint(const char *option);

// The demo lumps of the WADs that are loaded, for the demo sequence of the
// title screen: the name of demo n (DEMO1 to DEMO9999, else NULL; in a
// buffer that the next call reuses), and the length of the lump of that
// name: -1 if the WADs do not have it (or for NULL), 0 if it is empty.
const char *LR_DemoName(int n);
int LR_DemoLength(const char *name);

// ---------------------------------------------------------------------
// lr_crispness.c - the Crispness menu settings, as core options (built
// into each game, with its table: lr_crispness_<game>.c)
// ---------------------------------------------------------------------

// The game's main function, once the configuration file was read (DOOM:
// once the game version is known).
void LR_CrispnessStartup(void);

// The core options changed while the game runs.
void LR_CrispnessUpdate(void);

// The Crispness settings as the core options have them, again (after the
// configuration file was read once more).
void LR_CrispnessReapply(void);

// ---------------------------------------------------------------------
// lr_content.c - IWAD/PWAD handling
// ---------------------------------------------------------------------

// The games of the core (lr_game.h), as the content tells them apart.
typedef enum
{
    LR_GAME_DOOM,
    LR_GAME_HERETIC,
    LR_GAME_HEXEN,
    LR_GAME_STRIFE,
} lr_game_id_t;

typedef struct
{
    lr_game_id_t game;  // the game of the IWAD
    char *iwad;         // IWAD to run
    char *pwad;         // PWAD loaded on top of it (or NULL)
    char *deh;          // DEHACKED patch next to the WAD (or NULL)
    const char *pack;   // "-pack" for renamed Final Doom IWADs (or NULL)
} lr_content_t;

// path: the WAD to run. search_dir: where the IWAD search for a PWAD
// starts (NULL for the folder of the PWAD). system_dir: one more folder
// for the IWADs (<system>/aycdoom), searched after the others (or NULL).
boolean LR_ResolveContent(const char *path, const char *search_dir,
                          const char *system_dir,
                          lr_content_t *content,
                          char *error, size_t error_len);
void LR_FreeContent(lr_content_t *content);


// ---------------------------------------------------------------------
// lr_timer.c - virtual clock advanced once per retro_run()
// ---------------------------------------------------------------------

void LR_TimerInit(unsigned fps);
void LR_TimerSetFPS(unsigned fps);
void LR_TimerWaitForNextTic(void);
unsigned LR_TimerGetFPS(void);
void LR_TimerAdvanceFrame(void);

// ---------------------------------------------------------------------
// lr_setup.c - crispy-doom-setup ("Boot Into Setup" core option)
// ---------------------------------------------------------------------

#define LR_SETUP_RUNNING 0
#define LR_SETUP_LAUNCH  1   // start the game
#define LR_SETUP_QUIT    2   // close the content

// The game ("doom", "heretic", "hexen" or "strife": the setup of that
// game) and its content, for the Level Warp window (before
// LR_SetupStart).
void LR_SetupSetContent(const char *game, const char *iwad, const char *pwad);
void LR_SetupStart(void);
int LR_SetupRunFrame(void);
void LR_SetupShutdown(void);

// Adds the game's command line arguments chosen in setup (Level Warp in
// DOOM); false if the game is to start from setup's choice once it has
// started (LR_SetupGetWarp and the game's LeaveSetup: the other games, a
// demo, or none).
boolean LR_SetupAddLaunchArgs(void (*add_arg)(const char *arg));

// The same choice for a game that already runs (setup came back after a
// reset): false if the game is to start at the title screen.
boolean LR_SetupGetWarp(lr_warp_t *warp);

// ---------------------------------------------------------------------
// lr_limiter.c - holds the framerate when the frontend does not
// ---------------------------------------------------------------------

void LR_LimiterFrame(void);
void LR_LimiterReset(void);
void LR_LimiterShutdown(void);

// ---------------------------------------------------------------------
// lr_video.c
// ---------------------------------------------------------------------

// Fills in the current geometry (based on the current SCREENWIDTH etc.).
void LR_VideoGetGeometry(struct retro_game_geometry *geom);

// Largest frame the video module can produce.
void LR_VideoGetMaxSize(unsigned *width, unsigned *height);

// Returns true if a new frame was produced since the last call, and
// gives access to it.
boolean LR_VideoTakeFrame(const uint32_t **pixels, unsigned *width,
                          unsigned *height, size_t *pitch);

// Returns the last frame produced (for frontends that cannot dupe).
boolean LR_VideoLastFrame(const uint32_t **pixels, unsigned *width,
                          unsigned *height, size_t *pitch);

// Set when the output geometry changed (resolution / aspect ratio).
boolean LR_VideoGeometryChanged(void);

// A picture of the game's own in the next frame, in place of its screen
// (Hexen's 640x480 startup screen): width x height color indices, shown
// at 4:3 as tall as the frame, black on either side.
void LR_VideoShowPicture(const byte *pixels, int width, int height,
                         const uint32_t *colors);

#ifndef CRISPY_TRUECOLOR
// The game's last palette again, at crispy->gamma's level.
void I_LR_ReapplyPalette(void);
#endif

// ---------------------------------------------------------------------
// lr_input.c
// ---------------------------------------------------------------------

// The device type announced for port 1 through
// RETRO_ENVIRONMENT_SET_CONTROLLER_INFO. The keyboard and the mouse are
// no device type: player one always has them (see lr_input.c).
#define LR_DEVICE_GAMEPAD        RETRO_DEVICE_JOYPAD

// The ports announced to the frontend: their controls can be bound for 16
// players, the game reads the first MAXLOCALPLAYERS (d_split.h).
#define LR_MAX_PORTS             16

void LR_InputSetCallbacks(retro_input_poll_t poll, retro_input_state_t state);
void LR_InputSetDevice(unsigned port, unsigned device);
void LR_InputRegisterControls(void);
void LR_InputPoll(void);
void LR_InputReset(void);

// Setup: reads the keyboard, mouse and gamepad for the text screen.
void LR_InputPollSetup(unsigned int now_ms);

// The game starts after setup: input still held is not a new press.
void LR_InputTakeHeldState(void);

// Called when setup comes back in front of the game (a reset with "Boot
// Into Setup"): what is held must not reach setup as a new press.
void LR_InputEnterSetup(void);

// Input settings that live in the core options (filled in by libretro.c).
typedef struct
{
    int deadzone;          // percent of the stick range ignored around center
    boolean invert_look;   // right stick Y (looking needs Allow Free Look)
    boolean keyboard_mouse; // Keyboard and Mouse Controls
} lr_input_options_t;

extern lr_input_options_t lr_input_options;
void LR_InputApplyOptions(void);

// ---------------------------------------------------------------------
// lr_sound.c / lr_opl.c
// ---------------------------------------------------------------------

#define LR_SAMPLE_RATE_DEFAULT 44100

// Output sample rate. Changing it takes effect at once (sound effects are
// resampled while mixing, the OPL emulator changes its output rate).
unsigned LR_SoundGetSampleRate(void);
void LR_SoundSetSampleRate(unsigned rate);

// Renders 'frames' stereo frames of sound effects and music.
void LR_SoundRender(int16_t *buffer, unsigned frames);

// OPL emulation backend (opl/opl.c driver): adds its output to a 32-bit
// stereo mix buffer.
void LR_OPLMix(int32_t *mix, unsigned frames);
void LR_OPLDelay(uint64_t us);
void LR_OPLSetSampleRate(unsigned rate);

#endif
