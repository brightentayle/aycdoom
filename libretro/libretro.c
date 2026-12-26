//
// AYCDoom - libretro port of Crispy Doom
//
// libretro entry points.
//
// The game runs on the frontend's thread: retro_load_game() runs
// D_DoomMain() up to the main loop, then each retro_run() advances the
// virtual clock by one frame and runs one iteration of the main loop
// (D_RunFrame), then hands over the frame and the audio of that frame.
//
// I_Error() and I_Quit() unwind back here with longjmp().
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

#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "config.h"
#include "a11y.h"
#include "crispy.h"
#include "deh_str.h"
#include "doomtype.h"
#include "i_endoom.h"
#include "i_input.h"
#include "i_joystick.h"
#include "i_sound.h"
#include "i_system.h"
#include "i_timer.h"
#include "i_video.h"
#include "m_argv.h"
#include "m_config.h"
#include "m_controls.h"
#include "m_misc.h"
#include "w_wad.h"
#include "z_zone.h"

#include "lr_game.h"
#include "lr_private.h"
#include "lr_render.h"
#include "lr_txt.h"
#include "libretro_core_options.h"

// Defined in src/m_config.c: configuration directory of the libretro build.
extern const char *lr_config_dir;
extern const char *lr_autoload_dir;

retro_environment_t lr_environ_cb;

// The game that runs, chosen by its IWAD; Doom until content is loaded.
const lr_game_t *lr_game = &lr_game_doom;

// The variables of the game that the shared code reads (d_loop.c,
// deh_main.c).
int *lr_leveltime;
deh_section_t **lr_deh_section_types;
const char **lr_deh_signatures;
static retro_video_refresh_t video_cb;
static retro_audio_sample_t audio_cb;
static retro_audio_sample_batch_t audio_batch_cb;
static retro_log_printf_t log_cb;

static boolean can_dupe = false;
static unsigned message_interface_version = 0;

// The game was started and has not ended (quit or error) since.
static boolean game_running = false;

// crispy-doom-setup is shown ("Boot Into Setup"); the game starts after.
static boolean setup_running = false;
static unsigned setup_frame_count = 0;

// retro_load_game() may only run once per process: Doom's state is
// global and is not reset.
static boolean game_ever_loaded = false;

static lr_content_t content;
static char *save_root = NULL;
static char *autoload_root = NULL;

// Error handling: jump_target is set while game code runs.
static jmp_buf *jump_target = NULL;
static char error_message[1024];
static boolean error_occurred = false;
static boolean quit_requested = false;

// LR_ScheduleQuit(): frames to wait (game frozen) before quitting.
static boolean quit_scheduled = false;
static unsigned quit_delay_frames = 0;

// Audio frames produced so far at the current rate and framerate.
static uint64_t audio_frame_count = 0;

// ---------------------------------------------------------------------
// Logging and messages
// ---------------------------------------------------------------------

void LR_Log(enum retro_log_level level, const char *fmt, ...)
{
    char buf[1024];
    va_list args;

    va_start(args, fmt);
    M_vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    if (log_cb != NULL)
    {
        log_cb(level, "[AYCDoom] %s", buf);
    }
    else
    {
        fprintf(stderr, "[AYCDoom] %s", buf);
    }
}

void LR_ShowMessage(const char *msg, unsigned frames)
{
    if (lr_environ_cb == NULL)
    {
        return;
    }

    if (message_interface_version >= 1)
    {
        struct retro_message_ext ext;

        memset(&ext, 0, sizeof(ext));
        ext.msg = msg;
        ext.duration = frames * 1000 / 60;
        ext.priority = 3;
        ext.level = RETRO_LOG_INFO;
        ext.target = RETRO_MESSAGE_TARGET_ALL;
        ext.type = RETRO_MESSAGE_TYPE_NOTIFICATION;
        ext.progress = -1;
        lr_environ_cb(RETRO_ENVIRONMENT_SET_MESSAGE_EXT, &ext);
    }
    else
    {
        struct retro_message message;

        message.msg = msg;
        message.frames = frames;
        lr_environ_cb(RETRO_ENVIRONMENT_SET_MESSAGE, &message);
    }
}

void LR_CoreOptionHint(const char *option)
{
    char msg[128];

    M_snprintf(msg, sizeof(msg),
               "%s: change it in Quick Menu > Core Options.", option);
    LR_ShowMessage(msg, 180);
}

// ---------------------------------------------------------------------
// Error and quit handling
// ---------------------------------------------------------------------

void LR_FatalError(const char *msg)
{
    M_StringCopy(error_message, msg, sizeof(error_message));
    error_occurred = true;

    LR_Log(RETRO_LOG_ERROR, "%s\n", msg);

    if (jump_target != NULL)
    {
        longjmp(*jump_target, 1);
    }

    abort();
}

void LR_QuitRequested(void)
{
    quit_requested = true;

    if (jump_target != NULL)
    {
        longjmp(*jump_target, 1);
    }

    abort();
}

void LR_ScheduleQuit(int ms)
{
    quit_scheduled = true;
    quit_delay_frames = (unsigned) (((uint64_t) ms * LR_TimerGetFPS() + 999)
                                    / 1000);
}

// Runs game code; returns false if it ended with I_Error() or I_Quit().
static boolean RunGuarded(void (*func)(void))
{
    jmp_buf env;
    jmp_buf *volatile previous = jump_target;
    volatile boolean completed = false;

    if (setjmp(env) == 0)
    {
        jump_target = &env;
        func();
        completed = true;
    }

    jump_target = previous;

    return completed;
}

static boolean StartEndoom(void);

// The game ended (quit or error): tell the frontend (after ENDOOM, if the
// game quit and showed one).
static void GameEnded(void)
{
    if (!game_running)
    {
        return;
    }

    game_running = false;

    if (error_occurred)
    {
        LR_ShowMessage(error_message, 600);
    }
    else if (quit_requested && StartEndoom())
    {
        return;
    }

    lr_environ_cb(RETRO_ENVIRONMENT_SHUTDOWN, NULL);
}

// The text screen that DOOM (ENDOOM), Heretic (ENDTEXT) and Strife
// (ENDSTRF) show as they quit (I_Endoom, from their exit functions;
// i_endoom.c is not part of the libretro build): once the game has quit,
// it shows in setup's text screen until a key or a button is pressed,
// then the content closes. Hexen has none.
static boolean endoom_pending;
static boolean endoom_running;
static unsigned endoom_frame_count;
static byte endoom_data[80 * 25 * 2];

void I_Endoom(byte *data)
{
    memcpy(endoom_data, data, sizeof(endoom_data));
    endoom_pending = true;
}

static void GetSetupGeometry(struct retro_game_geometry *geometry);

// The game has quit: ENDOOM, if it gave one. True if it shows.
static boolean StartEndoom(void)
{
    struct retro_game_geometry geometry;

    if (!endoom_pending)
    {
        return false;
    }

    endoom_pending = false;

    if (!TXT_LR_StartScreen(endoom_data))
    {
        return false;
    }

    // (what is held now, the button that quit, is no new press)
    LR_InputEnterSetup();
    endoom_running = true;
    endoom_frame_count = 0;

    GetSetupGeometry(&geometry);
    lr_environ_cb(RETRO_ENVIRONMENT_SET_GEOMETRY, &geometry);

    return true;
}

static void EndEndoom(void)
{
    if (endoom_running)
    {
        TXT_LR_EndScreen();
        endoom_running = false;
    }
}

static void OutputAudio(boolean silent);

static void RunEndoomFrame(void)
{
    const unsigned ms = (unsigned) ((uint64_t) endoom_frame_count * 1000
                                    / LR_TimerGetFPS());

    ++endoom_frame_count;

    LR_InputPollSetup(ms);
    TXT_LR_SetTime(ms);     // (the blinking characters)
    TXT_LR_DrawScreen();

    video_cb(TXT_LR_GetFramebuffer(), TXT_LR_SCREEN_WIDTH,
             TXT_LR_SCREEN_HEIGHT, TXT_LR_SCREEN_WIDTH * sizeof(uint32_t));
    OutputAudio(true);

    if (TXT_LR_ScreenKeyPressed())
    {
        EndEndoom();
        lr_environ_cb(RETRO_ENVIRONMENT_SHUTDOWN, NULL);
    }
}

// net_gui.c (textscreen) is not part of the libretro build; it is only
// used by network games, which the core does not offer.
void NET_WaitForLaunch(void)
{
}

// ---------------------------------------------------------------------
// Core options
// ---------------------------------------------------------------------

typedef struct
{
    // Visuals
    int hires;
    int widescreen;         // RATIO_*
    int aspect_correction;
    unsigned fps;
    int gamma;              // crispy->gamma: 0 to 17, 9 off
    int textureless_visplanes; // LR_TEXTURELESS_*: Textureless Visplanes
    int textureless_walls;  // LR_TEXTURELESS_*: Textureless Walls
    boolean textureless_sky; // Textureless Sky
    int detail;             // Heretic, Hexen, Strife: Graphic Detail
    int alt_gauntlet;       // Hexen: Alt. Gauntlet Animation

    // Visuals: Chocolate Doom's accessibility settings
    int sector_lighting;
    int weapon_flash;
    int weapon_pspr;
    int palette_changes;
    int invul_colormap;
    int weapon_palette;
    int extra_lighting;

    // Audio
    int sfx_device;         // SNDDEVICE_*
    int music_device;       // SNDDEVICE_*
    boolean opl3;
    int pitch_shift;
    unsigned sample_rate;

    // Input settings
    int keyboard_mouse;
    int always_run;         // 0: off, 1: on, 2: SR50
    lr_menu_layout_t menu_layout;
    boolean black_borders;
    boolean fix_intermission_delay;
    int run_centers_view;
    int arrow_turn_speed;
    int arrow_turn_speed_run;
    int quickturn;
    int quickturn_window;   // ms
    int shorttics;
    int pad_deadzone;
    int pad_move_speed;
    int pad_turn_speed;
    int pad_look_speed;
    int pad_invert_look;
    int mouse_vertical;
    int mouse_dclick_use;
    float mouse_accel;
    int mouse_threshold;
    float mouse_accel_y;
    int mouse_threshold_y;

    // Compatibility
    int vanilla_savegame_limit;
    int vanilla_demo_limit;

    // Skins: players 1 to 16
    char skin[LR_MAXLOCALPLAYERS][LR_SKIN_NAME_LEN];
    int skin_doompal;

    // Multiplayer
    lr_split_layout_t split2p;
    lr_split_layout_t split3p;
    lr_split_layout_t split4p;
    lr_split_layout_t split8p;
    int spawn_shotgun;
    int keep_keys;
    int keep_weapons;
    int automap_peek;

    // General
    int graphical_startup;
} core_options_t;

static core_options_t options;

// The skin options of players 1 to 16.
static const char *const skin_option_keys[LR_MAXLOCALPLAYERS] =
{
    "aycdoom_skin", "aycdoom_skin_p2", "aycdoom_skin_p3", "aycdoom_skin_p4",
    "aycdoom_skin_p5", "aycdoom_skin_p6", "aycdoom_skin_p7", "aycdoom_skin_p8",
    "aycdoom_skin_p9", "aycdoom_skin_p10", "aycdoom_skin_p11", "aycdoom_skin_p12",
    "aycdoom_skin_p13", "aycdoom_skin_p14", "aycdoom_skin_p15", "aycdoom_skin_p16",
};

static boolean IsSkinOption(const char *key)
{
    int i;

    for (i = 0; i < LR_MAXLOCALPLAYERS; i++)
    {
        if (!strcmp(key, skin_option_keys[i]))
        {
            return true;
        }
    }

    return false;
}

static const char *GetOption(const char *key)
{
    struct retro_variable var;

    var.key = key;
    var.value = NULL;

    if (lr_environ_cb != NULL
     && lr_environ_cb(RETRO_ENVIRONMENT_GET_VARIABLE, &var)
     && var.value != NULL)
    {
        return var.value;
    }

    return NULL;
}

// The default value of an option, from the definitions.
static const char *DefaultOption(const char *key)
{
    size_t i;

    for (i = 0; option_defs_us[i].key != NULL; ++i)
    {
        if (!strcmp(option_defs_us[i].key, key))
        {
            return option_defs_us[i].default_value;
        }
    }

    return "";
}

static const char *OptionValue(const char *key)
{
    const char *value = GetOption(key);

    return value != NULL ? value : DefaultOption(key);
}

const char *LR_CoreOptionValue(const char *key)
{
    return OptionValue(key);
}

const char *LR_CoreOptionDefault(const char *key)
{
    return DefaultOption(key);
}

static boolean OptionEnabled(const char *key)
{
    return !strcmp(OptionValue(key), "enabled");
}

// Visuals > Textureless Visplanes and Walls: OFF, ON (lit) or Fullbright
static int TexturelessLevel(const char *key)
{
    const char *value = OptionValue(key);

    return !strcmp(value, "fullbright") ? LR_TEXTURELESS_FULLBRIGHT
         : !strcmp(value, "lit") ? LR_TEXTURELESS_LIT
         : LR_TEXTURELESS_OFF;
}

static int OptionInt(const char *key)
{
    return atoi(OptionValue(key));
}

// "Gamma Correction": the values of the option, in the order of Crispy
// Doom's 18 gamma levels (9 is off).
static const char *const gamma_values[] =
{
    "-4", "-3.6", "-3.2", "-2.8", "-2.4", "-2.0", "-1.6", "-1.2", "-0.8",
    "off", "0.5", "1", "1.5", "2", "2.5", "3", "3.5", "4",
};

static int GammaLevel(const char *value)
{
    int i;

    for (i = 0; i < (int) arrlen(gamma_values); i++)
    {
        if (!strcmp(value, gamma_values[i]))
        {
            return i;
        }
    }

    return 9;
}

// The game shows crispy->gamma's level, as after its gamma key.
static void GammaChanged(void)
{
    if (lr_game->GammaChanged != NULL)
    {
        lr_game->GammaChanged();
    }
}

static void ReadCoreOptions(core_options_t *o)
{
    const char *value;
    int i;

    // Visuals
    o->hires = strcmp(OptionValue("aycdoom_hires"), "disabled") != 0;

    value = OptionValue("aycdoom_widescreen");
    if (!strcmp(value, "3:2"))
        o->widescreen = RATIO_3_2;
    else if (!strcmp(value, "16:10"))
        o->widescreen = RATIO_16_10;
    else if (!strcmp(value, "16:9"))
        o->widescreen = RATIO_16_9;
    else if (!strcmp(value, "21:9"))
        o->widescreen = RATIO_21_9;
    else
        o->widescreen = RATIO_ORIG;

    o->aspect_correction = OptionEnabled("aycdoom_aspect_correction");

    o->fps = (unsigned) OptionInt("aycdoom_framerate");
    if (o->fps < TICRATE || o->fps > 1000)
    {
        o->fps = TICRATE;
    }

    o->gamma = GammaLevel(OptionValue("aycdoom_gamma"));
    o->textureless_visplanes = TexturelessLevel("aycdoom_textureless_visplanes");
    o->textureless_walls = TexturelessLevel("aycdoom_textureless_walls");
    o->textureless_sky = !strcmp(OptionValue("aycdoom_textureless_sky"), "on");
    value = OptionValue("aycdoom_detail");
    o->detail = !strcmp(value, "potato") ? LR_DETAIL_POTATO
              : !strcmp(value, "low") ? 1 : 0;
    o->alt_gauntlet = OptionEnabled("aycdoom_alt_gauntlet");

    o->sector_lighting = OptionEnabled("aycdoom_a11y_sector_lighting");
    o->weapon_flash = OptionEnabled("aycdoom_a11y_weapon_flash");
    o->weapon_pspr = OptionEnabled("aycdoom_a11y_weapon_pspr");
    o->palette_changes = OptionEnabled("aycdoom_a11y_palette_changes");
    o->invul_colormap = OptionEnabled("aycdoom_a11y_invul_colormap");
    o->weapon_palette = OptionEnabled("aycdoom_a11y_weapon_palette");
    o->extra_lighting = BETWEEN(0, 8, OptionInt("aycdoom_a11y_extra_lighting"));

    // Audio
    value = OptionValue("aycdoom_sfx");
    if (!strcmp(value, "pcspeaker"))
        o->sfx_device = SNDDEVICE_PCSPEAKER;
    else if (!strcmp(value, "disabled"))
        o->sfx_device = SNDDEVICE_NONE;
    else
        o->sfx_device = SNDDEVICE_SB;

    value = OptionValue("aycdoom_music");
    o->music_device = strcmp(value, "disabled") ? SNDDEVICE_SB : SNDDEVICE_NONE;
    o->opl3 = strcmp(value, "opl2") != 0;

    o->pitch_shift = OptionEnabled("aycdoom_pitchshift");

    o->sample_rate = (unsigned) OptionInt("aycdoom_samplerate");
    if (o->sample_rate < 8000 || o->sample_rate > 192000)
    {
        o->sample_rate = LR_SAMPLE_RATE_DEFAULT;
    }

    // Input
    o->keyboard_mouse = OptionEnabled("aycdoom_kbm");
    o->always_run = !strcmp(OptionValue("aycdoom_always_run"), "sr50") ? 2
                  : OptionEnabled("aycdoom_always_run") ? 1 : 0;
    o->run_centers_view = OptionEnabled("aycdoom_run_centers_view");
    o->arrow_turn_speed = BETWEEN(0, 20, OptionInt("aycdoom_arrow_turn_speed"));
    o->arrow_turn_speed_run = BETWEEN(0, 20, OptionInt("aycdoom_arrow_turn_speed_run"));
    o->quickturn = OptionEnabled("aycdoom_quickturn");
    o->quickturn_window = BETWEEN(100, 300, OptionInt("aycdoom_quickturn_window"));
    o->shorttics = OptionEnabled("aycdoom_shorttics");
    o->pad_deadzone = BETWEEN(0, 90, OptionInt("aycdoom_pad_deadzone"));
    o->pad_move_speed = BETWEEN(0, 20, OptionInt("aycdoom_pad_move_speed"));
    o->pad_turn_speed = BETWEEN(0, 20, OptionInt("aycdoom_pad_turn_speed"));
    o->pad_look_speed = BETWEEN(0, 20, OptionInt("aycdoom_pad_look_speed"));
    o->pad_invert_look = OptionEnabled("aycdoom_pad_invert_look");
    o->mouse_vertical = OptionEnabled("aycdoom_mouse_vertical");
    o->mouse_dclick_use = OptionEnabled("aycdoom_mouse_dclick_use");
    o->mouse_accel = (float) atof(OptionValue("aycdoom_mouse_accel"));
    o->mouse_threshold = BETWEEN(0, 32, OptionInt("aycdoom_mouse_threshold"));
    o->mouse_accel_y = (float) atof(OptionValue("aycdoom_mouse_accel_y"));
    o->mouse_threshold_y = BETWEEN(0, 32,
                                   OptionInt("aycdoom_mouse_threshold_y"));

    if (o->mouse_accel < 1.0f || o->mouse_accel > 5.0f)
    {
        o->mouse_accel = 2.0f;
    }

    if (o->mouse_accel_y < 1.0f || o->mouse_accel_y > 5.0f)
    {
        o->mouse_accel_y = 1.0f;
    }

    // Skins
    for (i = 0; i < LR_MAXLOCALPLAYERS; i++)
    {
        M_StringCopy(o->skin[i], OptionValue(skin_option_keys[i]),
                     sizeof(o->skin[i]));
    }
    o->skin_doompal = OptionEnabled("aycdoom_skin_doompal");

    // Multiplayer
    o->split2p = !strcmp(OptionValue("aycdoom_split2p"), "vertical")
               ? LR_SPLIT_VERTICAL : LR_SPLIT_HORIZONTAL;
    o->split3p = !strcmp(OptionValue("aycdoom_split3p"), "vertical")
               ? LR_SPLIT_VERTICAL : LR_SPLIT_HORIZONTAL;
    value = OptionValue("aycdoom_split4p");
    o->split4p = !strcmp(value, "vertical") ? LR_SPLIT_VERTICAL
               : !strcmp(value, "headtohead") ? LR_SPLIT_HEADTOHEAD
               : LR_SPLIT_HORIZONTAL;
    o->split8p = !strcmp(OptionValue("aycdoom_split8p"), "headtohead")
               ? LR_SPLIT_HEADTOHEAD : LR_SPLIT_BOXED;
    o->spawn_shotgun = OptionEnabled("aycdoom_spawn_shotgun");
    o->keep_keys = OptionEnabled("aycdoom_keep_keys");
    o->keep_weapons = OptionEnabled("aycdoom_keep_weapons");
    o->automap_peek = OptionEnabled("aycdoom_automap_peek");
    o->graphical_startup = OptionEnabled("aycdoom_graphical_startup");

    // HUD/Menus
    value = OptionValue("aycdoom_menulayout");
    if (!strcmp(value, "doom"))
        o->menu_layout = LR_MENU_LAYOUT_DOOM;
    else if (!strcmp(value, "doom2"))
        o->menu_layout = LR_MENU_LAYOUT_DOOM2;
    else if (!strcmp(value, "raven"))
        o->menu_layout = LR_MENU_LAYOUT_RAVEN;
    else
        o->menu_layout = LR_MENU_LAYOUT_DEFAULT;

    o->black_borders = OptionEnabled("aycdoom_black_borders");
    o->fix_intermission_delay = OptionEnabled("aycdoom_fix_intermission");

    // Compatibility
    o->vanilla_savegame_limit = OptionEnabled("aycdoom_vanilla_savegame_limit");
    o->vanilla_demo_limit = OptionEnabled("aycdoom_vanilla_demo_limit");
}

static void ApplyFramerate(const core_options_t *o)
{
    crispy->uncapped = o->fps > TICRATE;
    crispy->fpslimit = crispy->uncapped ? (int) o->fps : 0;
}

static void ApplySoundDevices(const core_options_t *o)
{
    snd_sfxdevice = o->sfx_device;
    snd_musicdevice = o->music_device;
    snd_dmxoption = o->opl3 ? (char *) "-opl3" : (char *) "";
}

static void ApplyAlwaysRun(const core_options_t *o)
{
    // A joyb_speed value of 20 (MAX_JOY_BUTTONS) or above means "always
    // run" (src/doom/g_game.c); 29 is what the setup program writes.
    joybspeed = o->always_run ? 29 : 2;
}

// The core options that the game applies itself.
static void ApplyGameOptions(const core_options_t *o)
{
    lr_game_options_t g;
    int i;

    memset(&g, 0, sizeof(g));
    g.quickturn = o->quickturn;
    g.quickturn_window = o->quickturn_window;
    g.sr50 = o->always_run == 2;
    g.shorttics = o->shorttics;
    g.vanilla_savegame_limit = o->vanilla_savegame_limit;
    g.vanilla_demo_limit = o->vanilla_demo_limit;
    g.menu_layout = o->menu_layout;
    g.black_borders = o->black_borders;
    g.fix_intermission_delay = o->fix_intermission_delay;
    for (i = 0; i < LR_MAXLOCALPLAYERS; i++)
    {
        M_StringCopy(g.skin[i], o->skin[i], sizeof(g.skin[i]));
    }
    g.skin_doompal = o->skin_doompal;
    g.split2p = o->split2p;
    g.split3p = o->split3p;
    g.split4p = o->split4p;
    g.split8p = o->split8p;
    g.spawn_shotgun = o->spawn_shotgun;
    g.keep_keys = o->keep_keys;
    g.keep_weapons = o->keep_weapons;
    g.graphical_startup = o->graphical_startup;
    g.detail = o->detail;
    g.alt_gauntlet = o->alt_gauntlet;

    if (lr_game->ApplyOptions != NULL)
    {
        lr_game->ApplyOptions(&g);
    }
}

static void ApplySimpleOptions(const core_options_t *o)
{
    snd_pitchshift = o->pitch_shift;

    // The games read these as they draw.
    a11y_sector_lighting = o->sector_lighting;
    a11y_weapon_flash = o->weapon_flash;
    a11y_weapon_pspr = o->weapon_pspr;
    a11y_palette_changes = o->palette_changes;
    a11y_invul_colormap = o->invul_colormap;
    a11y_weapon_palette = o->weapon_palette;
    a11y_extra_lighting = o->extra_lighting;
    lr_textureless_visplanes = o->textureless_visplanes;
    lr_textureless_walls = o->textureless_walls;
    lr_textureless_sky = o->textureless_sky;
    lr_automap_peek = o->automap_peek;

    runcentering = o->run_centers_view;
    arrowturn_sensitivity = o->arrow_turn_speed;
    arrowturn_sensitivity_run = o->arrow_turn_speed_run;
    joystick_move_sensitivity = o->pad_move_speed;
    joystick_turn_sensitivity = o->pad_turn_speed;
    joystick_look_sensitivity = o->pad_look_speed;
    lr_input_options.deadzone = o->pad_deadzone;
    lr_input_options.invert_look = o->pad_invert_look;
    lr_input_options.keyboard_mouse = o->keyboard_mouse;

    novert = !o->mouse_vertical;
    dclick_use = o->mouse_dclick_use;
    mouse_acceleration = o->mouse_accel;
    mouse_threshold = o->mouse_threshold;
    mouse_acceleration_y = o->mouse_accel_y;
    mouse_threshold_y = o->mouse_threshold_y;

    ApplyGameOptions(o);
    LR_InputApplyOptions();
}

// Called by D_DoomMain() right after the configuration file was loaded:
// the core options take precedence over it.
void LR_ApplyCoreOptions(void)
{
    const core_options_t *o = &options;

    crispy->hires = o->hires;
    crispy->widescreen = o->widescreen;
    aspect_ratio_correct = o->aspect_correction;

    // (the game's gamma key cycles it from there; back from setup, the
    // palette made again)
    crispy->gamma = o->gamma;
    if (game_running)
    {
        GammaChanged();
    }

    ApplyFramerate(o);
    ApplySoundDevices(o);
    ApplyAlwaysRun(o);
    ApplySimpleOptions(o);
}

// Setup's text screen: 640x400, shown at 4:3 like a VGA text mode.
static void GetSetupGeometry(struct retro_game_geometry *geometry)
{
    unsigned max_w, max_h;

    LR_VideoGetMaxSize(&max_w, &max_h);

    geometry->base_width = TXT_LR_SCREEN_WIDTH;
    geometry->base_height = TXT_LR_SCREEN_HEIGHT;
    geometry->max_width = max_w > TXT_LR_SCREEN_WIDTH ? max_w : TXT_LR_SCREEN_WIDTH;
    geometry->max_height = max_h > TXT_LR_SCREEN_HEIGHT ? max_h : TXT_LR_SCREEN_HEIGHT;
    geometry->aspect_ratio = 4.0f / 3.0f;
}

static void GetAVInfo(struct retro_system_av_info *info)
{
    memset(info, 0, sizeof(*info));

    if (setup_running || endoom_running)
    {
        GetSetupGeometry(&info->geometry);
    }
    else
    {
        LR_VideoGetGeometry(&info->geometry);
    }

    info->timing.fps = (double) LR_TimerGetFPS();
    info->timing.sample_rate = (double) LR_SoundGetSampleRate();
}

// The options changed while the game runs (called in a guarded section).
static void ApplyOptionChanges(void)
{
    core_options_t o;
    boolean av_changed = false;

    ReadCoreOptions(&o);

    if (o.hires != options.hires || o.widescreen != options.widescreen
     || o.aspect_correction != options.aspect_correction)
    {
        // Applied after the current frame (geometry follows).
        if (lr_game->SetVideoMode != NULL)
        {
            lr_game->SetVideoMode(o.hires, o.widescreen, o.aspect_correction);
        }
    }

    if (o.fps != options.fps)
    {
        LR_TimerSetFPS(o.fps);
        LR_LimiterReset();
        ApplyFramerate(&o);
        av_changed = true;
    }

    if (o.sample_rate != options.sample_rate)
    {
        LR_SoundSetSampleRate(o.sample_rate);
        av_changed = true;
    }

    if (o.always_run != options.always_run)
    {
        ApplyAlwaysRun(&o);
    }

    // Only when it changed: the gamma key's choice stays until then.
    if (o.gamma != options.gamma)
    {
        crispy->gamma = o.gamma;
        GammaChanged();
    }

    ApplySimpleOptions(&o);

    if (lr_game->CrispnessUpdate != NULL)
    {
        lr_game->CrispnessUpdate();
    }

    if (o.sfx_device != options.sfx_device
     || o.music_device != options.music_device || o.opl3 != options.opl3)
    {
        ApplySoundDevices(&o);
        options = o;

        if (lr_game->RestartSoundDevices != NULL)
        {
            lr_game->RestartSoundDevices();
        }
    }

    options = o;

    if (av_changed)
    {
        struct retro_system_av_info info;

        GetAVInfo(&info);
        lr_environ_cb(RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO, &info);
        audio_frame_count = 0;
    }
}

// ---------------------------------------------------------------------
// Paths
// ---------------------------------------------------------------------

static char *StripTrailingSeparators(const char *path)
{
    char *result = M_StringDuplicate(path);
    size_t len = strlen(result);

    while (len > 1 && (result[len - 1] == '/' || result[len - 1] == '\\'))
    {
        result[--len] = '\0';
    }

    return result;
}

// <frontend save directory>/AYCDoom/ (no extra folder if the frontend
// already sorts saves into a folder named after the core).
static char *GetSaveRoot(void)
{
    const char *dir = NULL;
    char *base;
    char *root;

    if (!lr_environ_cb(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &dir)
     || dir == NULL || dir[0] == '\0')
    {
        LR_Log(RETRO_LOG_WARN, "No save directory from the frontend, "
                               "using the content folder.\n");
        base = M_DirName(content.pwad != NULL ? content.pwad : content.iwad);
    }
    else
    {
        base = StripTrailingSeparators(dir);
    }

    // The frontend normally creates its save directory; just in case.
    M_MakeDirectory(base);

    if (!strcasecmp(M_BaseName(base), "AYCDoom"))
    {
        root = M_StringJoin(base, DIR_SEPARATOR_S, NULL);
    }
    else
    {
        root = M_StringJoin(base, DIR_SEPARATOR_S, "AYCDoom",
                            DIR_SEPARATOR_S, NULL);
    }

    free(base);

    M_MakeDirectory(root);

    return root;
}

// <frontend system directory>/aycdoom/autoload, made if missing: Crispy
// Doom's autoload folders (doom-all, one per IWAD, one per PWAD...) go in
// there. Without a system directory, <save root>/autoload.
static char *GetAutoloadRoot(void)
{
    const char *dir = NULL;
    char *base;
    char *aycdoom;
    char *root;

    if (!lr_environ_cb(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, &dir)
     || dir == NULL || dir[0] == '\0')
    {
        LR_Log(RETRO_LOG_WARN, "No system directory from the frontend, "
                               "autoload folders go in the save folder.\n");
        root = M_StringJoin(save_root, "autoload", NULL);
        M_MakeDirectory(root);
        return root;
    }

    base = StripTrailingSeparators(dir);
    M_MakeDirectory(base);

    aycdoom = M_StringJoin(base, DIR_SEPARATOR_S, "aycdoom", NULL);
    M_MakeDirectory(aycdoom);

    root = M_StringJoin(aycdoom, DIR_SEPARATOR_S, "autoload", NULL);
    M_MakeDirectory(root);

    free(aycdoom);
    free(base);

    return root;
}

// ---------------------------------------------------------------------
// Demos
// ---------------------------------------------------------------------

// <system>/aycdoom/demos: the demos of Setup's "Record a demo" and
// "Replay a demo", DOOM's; those of Heretic, Hexen and Strife each in a
// folder of their own in it (demos/heretic, demos/hexen, demos/strife),
// as a game plays only its own demos and their files do not always say
// which game they are of. NULL without a system directory.
const char *LR_GetDemosDir(void)
{
    static char *demos_dir = NULL;
    static const lr_game_t *demos_game = NULL;
    const char *dir = NULL;
    char *base;

    if (demos_dir != NULL && demos_game == lr_game)
    {
        return demos_dir;
    }

    free(demos_dir);
    demos_dir = NULL;

    if (!lr_environ_cb(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, &dir)
     || dir == NULL || dir[0] == '\0')
    {
        return NULL;
    }

    base = StripTrailingSeparators(dir);

    if (lr_game == &lr_game_doom)
    {
        demos_dir = M_StringJoin(base, DIR_SEPARATOR_S, "aycdoom",
                                 DIR_SEPARATOR_S, "demos", NULL);
    }
    else
    {
        demos_dir = M_StringJoin(base, DIR_SEPARATOR_S, "aycdoom",
                                 DIR_SEPARATOR_S, "demos",
                                 DIR_SEPARATOR_S, lr_game->name, NULL);
    }

    demos_game = lr_game;
    free(base);

    return demos_dir;
}

// A new demo: [WAD]-[date_time]-[N]P in the demos folder, without ".lmp"
// (G_RecordDemo() adds it, and a number if the file exists). The WAD is
// the PWAD if there is one, else the IWAD, without its extension.
char *LR_NewDemoName(int numplayers)
{
    const char *demos = LR_GetDemosDir();
    const char *wad = M_BaseName(content.pwad != NULL ? content.pwad
                                                      : content.iwad);
    char *wadname, *dot, *result, *aycdoom;
    char stamp[32];
    char players[16];
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);

    if (demos == NULL)
    {
        return NULL;
    }

    // <system>/aycdoom/demos (and the game's folder in it), made if
    // needed.
    aycdoom = M_DirName(demos);

    if (lr_game != &lr_game_doom)
    {
        char *top = M_DirName(aycdoom);

        M_MakeDirectory(top);
        free(top);
    }

    M_MakeDirectory(aycdoom);
    M_MakeDirectory(demos);
    free(aycdoom);

    wadname = M_StringDuplicate(wad);
    dot = strrchr(wadname, '.');

    if (dot != NULL && dot != wadname)
    {
        *dot = '\0';
    }

    if (tm == NULL || !strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", tm))
    {
        M_StringCopy(stamp, "00000000_000000", sizeof(stamp));
    }

    M_snprintf(players, sizeof(players), "%dP", numplayers);
    result = M_StringJoin(demos, DIR_SEPARATOR_S, wadname, "-", stamp, "-",
                          players, NULL);
    free(wadname);

    return result;
}

// A demo file of Setup's "Replay a demo", read whole into the zone
// (PU_STATIC); NULL if it cannot be read (*length -1) or is empty (0).
byte *LR_ReadDemoFile(const char *path, int *length)
{
    FILE *f = M_fopen(path, "rb");
    long size = -1;
    byte *data = NULL;

    if (f != NULL && fseek(f, 0, SEEK_END) == 0)
    {
        size = ftell(f);
    }

    if (size > 0 && size < 0x40000000 && fseek(f, 0, SEEK_SET) == 0)
    {
        data = Z_Malloc(size, PU_STATIC, NULL);

        if (fread(data, 1, size, f) != (size_t) size)
        {
            Z_Free(data);
            data = NULL;
            size = -1;
        }
    }
    else if (size != 0)
    {
        size = -1;
    }

    if (f != NULL)
    {
        fclose(f);
    }

    *length = (int) size;
    return data;
}

static unsigned int ReadLE32(const byte *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned int) p[3] << 24);
}

// Whether a command line (the CMDLINE lump of a demo footer) has the
// parameter parm: words apart, a quoted one (a file name) is one word.
static boolean CmdlineHasParm(const char *cmdline, int length,
                              const char *parm)
{
    const size_t parmlen = strlen(parm);
    int i = 0;

    while (i < length)
    {
        int start, end;

        if (cmdline[i] == ' ' || cmdline[i] == '\t' || cmdline[i] == '\n')
        {
            i++;
            continue;
        }

        if (cmdline[i] == '"')
        {
            for (i++; i < length && cmdline[i] != '"'; i++);
            i++;
            continue;
        }

        start = i;

        while (i < length && cmdline[i] != ' ' && cmdline[i] != '\t'
            && cmdline[i] != '\n')
        {
            i++;
        }

        end = i;

        if ((size_t) (end - start) == parmlen
         && !strncasecmp(cmdline + start, parm, parmlen))
        {
            return true;
        }
    }

    return false;
}

// The footer that Crispy Doom's games and the core write after a demo's
// end marker: a small WAD with a PORTNAME and a CMDLINE lump, the
// command line that plays the demo back. Whether that has parm (as
// "-deathmatch", which Heretic's and Hexen's demo headers do not say).
boolean LR_DemoFooterHasParm(const byte *footer, int length,
                             const char *parm)
{
    unsigned int numlumps, dirofs, i;

    if (footer == NULL || length < 12 || memcmp(footer, "PWAD", 4))
    {
        return false;
    }

    numlumps = ReadLE32(footer + 4);
    dirofs = ReadLE32(footer + 8);

    for (i = 0; i < numlumps && dirofs <= (unsigned int) length
             && (unsigned int) length - dirofs >= 16 * (i + 1); i++)
    {
        const byte *entry = footer + dirofs + 16 * i;
        const unsigned int pos = ReadLE32(entry);
        const unsigned int size = ReadLE32(entry + 4);

        if (memcmp(entry + 8, "CMDLINE", 8))
        {
            continue;
        }

        if (pos > (unsigned int) length || size > (unsigned int) length - pos)
        {
            return false;
        }

        return CmdlineHasParm((const char *) footer + pos, (int) size, parm);
    }

    return false;
}

// Heretic, Hexen and Strife: something the original could not play back
// the same is in the demo being recorded (what: a string constant): a
// toast, once per demo (LR_DemoWarningsReset: a new one).
#define MAX_DEMO_WARNINGS 16
static const char *demo_warnings[MAX_DEMO_WARNINGS];
static int num_demo_warnings;

void LR_DemoWarningsReset(void)
{
    num_demo_warnings = 0;
}

void LR_DemoNotVanilla(const char *demoname, const char *what)
{
    char msg[200];
    int i;

    for (i = 0; i < num_demo_warnings; i++)
    {
        if (demo_warnings[i] == what)
        {
            return;
        }
    }

    if (num_demo_warnings < MAX_DEMO_WARNINGS)
    {
        demo_warnings[num_demo_warnings++] = what;
    }

    M_snprintf(msg, sizeof(msg), "Not vanilla: %s", what);
    fprintf(stderr, "Demo %s: %s\n", demoname != NULL ? demoname : "", msg);
    LR_ShowMessage(msg, 360);
}

// The toast of a demo that starts recording; a warning of its first level
// (as it loaded) again after it, as the toast would hide it.
void LR_DemoRecordingToast(const char *demoname)
{
    char msg[256];

    M_snprintf(msg, sizeof(msg), "Recording demo: %s", M_BaseName(demoname));
    LR_ShowMessage(msg, 240);

    if (num_demo_warnings > 0)
    {
        M_snprintf(msg, sizeof(msg), "Not vanilla: %s",
                   demo_warnings[num_demo_warnings - 1]);
        LR_ShowMessage(msg, 360);
    }
}

// ---------------------------------------------------------------------
// Skins
// ---------------------------------------------------------------------

// The values of the "Player Skin" option after "default": the skins of
// <system>/aycdoom/skins/doom-all, as many as an option can list.
#define MAX_SKIN_VALUES (RETRO_NUM_CORE_OPTION_VALUES_MAX - 2)

static char skin_values[MAX_SKIN_VALUES][LR_SKIN_NAME_LEN];
static char skin_labels[MAX_SKIN_VALUES][LR_SKIN_NAME_LEN];
static int num_skin_values;
static char *listed_skins_dir = NULL;   // the folder the option lists
static char *skins_dir = NULL;          // the folder the game reads

// <system>/aycdoom/skins/doom-all: the skins of the Doom games (the
// skins of other games will go in folders of their own). NULL without a
// system directory.
static char *SystemSkinsDir(retro_environment_t cb, boolean make)
{
    const char *dir = NULL;
    char *base;
    char *aycdoom;
    char *skins;
    char *result;

    if (!cb(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, &dir)
     || dir == NULL || dir[0] == '\0')
    {
        return NULL;
    }

    base = StripTrailingSeparators(dir);
    aycdoom = M_StringJoin(base, DIR_SEPARATOR_S, "aycdoom", NULL);
    skins = M_StringJoin(aycdoom, DIR_SEPARATOR_S, "skins", NULL);
    result = M_StringJoin(skins, DIR_SEPARATOR_S, "doom-all", NULL);

    if (make)
    {
        M_MakeDirectory(base);
        M_MakeDirectory(aycdoom);
        M_MakeDirectory(skins);
        M_MakeDirectory(result);
    }

    free(skins);
    free(aycdoom);
    free(base);

    return result;
}

// Without a system directory: <save root>/skins/doom-all.
static char *GetSkinsDir(void)
{
    char *dir = SystemSkinsDir(lr_environ_cb, true);
    char *skins;

    if (dir != NULL)
    {
        return dir;
    }

    skins = M_StringJoin(save_root, "skins", NULL);
    dir = M_StringJoin(skins, DIR_SEPARATOR_S, "doom-all", NULL);
    M_MakeDirectory(skins);
    M_MakeDirectory(dir);
    free(skins);

    return dir;
}

static void AddSkinValue(const char *value, const char *label, void *data)
{
    if (num_skin_values < MAX_SKIN_VALUES)
    {
        M_StringCopy(skin_values[num_skin_values], value, LR_SKIN_NAME_LEN);
        M_StringCopy(skin_labels[num_skin_values], label, LR_SKIN_NAME_LEN);
        num_skin_values++;
    }
}

// The core options of the other games: the rest are DOOM's alone (its
// own Crispness options, splitscreen, Walk Over/Under Monsters...),
// hidden while another game runs. The Crispness settings of Heretic,
// Hexen and Strife are core options too (lr_crispness_<game>.c): DOOM's
// where they are the same, the game's own where their values are not.
#define IN_DOOM    (1u << LR_GAME_DOOM)
#define IN_HERETIC (1u << LR_GAME_HERETIC)
#define IN_HEXEN   (1u << LR_GAME_HEXEN)
#define IN_STRIFE  (1u << LR_GAME_STRIFE)
#define IN_RAVEN   (IN_HERETIC | IN_HEXEN)
#define IN_ALL     (IN_DOOM | IN_RAVEN | IN_STRIFE)

static const struct
{
    const char *key;
    unsigned int games;     // the games that use it
} game_options[] =
{
    { "aycdoom_boot_setup",             IN_ALL },
    { "aycdoom_graphical_startup",      IN_HEXEN },
    { "aycdoom_menulayout",             IN_ALL },
    // (the Crispness settings: Gameplay, HUD/Menus, Automap)
    { "aycdoom_bobfactor",              IN_ALL },
    { "aycdoom_centerweapon",           IN_ALL },
    { "aycdoom_crosshair_raven",        IN_RAVEN },
    { "aycdoom_crosshair_strife",       IN_STRIFE },
    { "aycdoom_crosshairtype_raven",    IN_RAVEN },
    { "aycdoom_crosshaircolor_heretic", IN_HERETIC },
    { "aycdoom_crosshaircolor_hexen",   IN_HEXEN },
    { "aycdoom_crosshairhealth",        IN_DOOM | IN_STRIFE },
    { "aycdoom_automapstats",           IN_DOOM | IN_HERETIC },
    { "aycdoom_leveltime",              IN_DOOM | IN_HERETIC | IN_STRIFE },
    { "aycdoom_secretmessage",          IN_DOOM | IN_HERETIC },
    { "aycdoom_defaultskill_heretic",   IN_HERETIC },
    { "aycdoom_defaultskill_hexen",     IN_HEXEN },
    { "aycdoom_defaultskill_strife",    IN_STRIFE },
    { "aycdoom_smoothmap",              IN_DOOM | IN_STRIFE },
    { "aycdoom_playercoords",           IN_ALL },
    { "aycdoom_hires",                  IN_ALL },
    { "aycdoom_widescreen",             IN_ALL },
    { "aycdoom_aspect_correction",      IN_ALL },
    { "aycdoom_framerate",              IN_ALL },
    { "aycdoom_gamma",                  IN_ALL },
    // (DOOM's Graphic Detail is in its Options menu)
    { "aycdoom_detail",                 IN_HERETIC | IN_HEXEN | IN_STRIFE },
    { "aycdoom_textureless_visplanes",  IN_ALL },
    { "aycdoom_textureless_walls",      IN_ALL },
    { "aycdoom_textureless_sky",        IN_ALL },
    { "aycdoom_translucency_raven",     IN_RAVEN },
    { "aycdoom_translucency_strife",    IN_STRIFE },
    { "aycdoom_smoothlight",            IN_ALL },
    { "aycdoom_brightmaps",             IN_DOOM | IN_RAVEN },
    { "aycdoom_alt_gauntlet",           IN_HEXEN },
    { "aycdoom_a11y_sector_lighting",   IN_ALL },
    { "aycdoom_a11y_weapon_flash",      IN_ALL },
    { "aycdoom_a11y_weapon_pspr",       IN_DOOM | IN_RAVEN },
    { "aycdoom_a11y_palette_changes",   IN_ALL },
    { "aycdoom_a11y_invul_colormap",    IN_DOOM | IN_HERETIC },
    { "aycdoom_a11y_weapon_palette",    IN_HEXEN | IN_STRIFE },
    { "aycdoom_a11y_extra_lighting",    IN_ALL },
    { "aycdoom_sfx",                    IN_ALL },
    { "aycdoom_pitchshift",             IN_DOOM | IN_RAVEN },
    { "aycdoom_music",                  IN_ALL },
    { "aycdoom_samplerate",             IN_ALL },
    { "aycdoom_soundfull",              IN_DOOM | IN_STRIFE },
    { "aycdoom_soundfix",               IN_DOOM | IN_STRIFE },
    { "aycdoom_sndchannels",            IN_ALL },
    { "aycdoom_soundmono",              IN_ALL },
    { "aycdoom_lvlwpnsnd",              IN_HERETIC },
    { "aycdoom_kbm",                    IN_ALL },
    { "aycdoom_always_run",             IN_ALL },
    { "aycdoom_freelook_hh",            IN_RAVEN | IN_STRIFE },
    { "aycdoom_mouselook",              IN_ALL },
    { "aycdoom_run_centers_view",       IN_DOOM | IN_STRIFE },
    { "aycdoom_pad_deadzone",           IN_ALL },
    { "aycdoom_pad_move_speed",         IN_ALL },
    { "aycdoom_pad_turn_speed",         IN_ALL },
    { "aycdoom_pad_look_speed",         IN_ALL },
    { "aycdoom_pad_invert_look",        IN_ALL },
    { "aycdoom_quickturn",              IN_ALL },
    { "aycdoom_quickturn_window",       IN_ALL },
    { "aycdoom_mouse_vertical",         IN_ALL },
    { "aycdoom_mouse_dclick_use",       IN_ALL },
    { "aycdoom_mouse_accel",            IN_ALL },
    { "aycdoom_mouse_threshold",        IN_ALL },
    { "aycdoom_mouse_accel_y",          IN_ALL },
    { "aycdoom_mouse_threshold_y",      IN_ALL },
    { "aycdoom_skin",                   IN_ALL },
    // (the local players: 16 in each game)
    { "aycdoom_skin_p2",                IN_ALL },
    { "aycdoom_skin_p3",                IN_ALL },
    { "aycdoom_skin_p4",                IN_ALL },
    { "aycdoom_skin_p5",                IN_ALL },
    { "aycdoom_skin_p6",                IN_ALL },
    { "aycdoom_skin_p7",                IN_ALL },
    { "aycdoom_skin_p8",                IN_ALL },
    { "aycdoom_skin_p9",                IN_ALL },
    { "aycdoom_skin_p10",               IN_ALL },
    { "aycdoom_skin_p11",               IN_ALL },
    { "aycdoom_skin_p12",               IN_ALL },
    { "aycdoom_skin_p13",               IN_ALL },
    { "aycdoom_skin_p14",               IN_ALL },
    { "aycdoom_skin_p15",               IN_ALL },
    { "aycdoom_skin_p16",               IN_ALL },
    { "aycdoom_split2p",                IN_ALL },
    // (DOOM's layouts of three, four and eight players)
    { "aycdoom_split3p",                IN_DOOM },
    { "aycdoom_split4p",                IN_DOOM },
    { "aycdoom_split8p",                IN_DOOM },
    // (Hexen's co-op players keep their keys and weapons as it is; Strife
    // has no co-op)
    { "aycdoom_spawn_shotgun",          IN_DOOM },
    { "aycdoom_keep_keys",              IN_DOOM | IN_HERETIC },
    { "aycdoom_keep_weapons",           IN_DOOM | IN_HERETIC },
    { "aycdoom_automap_peek",           IN_ALL },
    { "aycdoom_vanilla_savegame_limit", IN_ALL },
};

static boolean GameUsesOption(lr_game_id_t game, const char *key)
{
    size_t i;

    for (i = 0; i < arrlen(game_options); i++)
    {
        if (!strcmp(key, game_options[i].key))
        {
            return (game_options[i].games & (1u << game)) != 0;
        }
    }

    return game == LR_GAME_DOOM;
}

// Shows the options of the game that runs, and only those.
static void ShowGameOptions(lr_game_id_t game)
{
    const struct retro_core_option_v2_definition *def;

    for (def = option_defs_us; def->key != NULL; def++)
    {
        struct retro_core_option_display display;

        display.key = def->key;
        display.visible = GameUsesOption(game, def->key);
        lr_environ_cb(RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY, &display);
    }
}

// Lists the skins of a folder (NULL: none) as the values of the "Player 1
// Skin" and "Player 2 Skin" options, after "default".
static void ListSkinValues(const char *dir)
{
    struct retro_core_option_v2_definition *def;
    int i;

    free(listed_skins_dir);
    listed_skins_dir = dir != NULL ? M_StringDuplicate(dir) : NULL;
    num_skin_values = 0;

    if (dir != NULL && lr_game->ListSkins != NULL)
    {
        lr_game->ListSkins(dir, AddSkinValue, NULL);
    }

    for (def = option_defs_us; def->key != NULL; def++)
    {
        if (!IsSkinOption(def->key))
        {
            continue;
        }

        for (i = 0; i < num_skin_values; i++)
        {
            def->values[i + 1].value = skin_values[i];
            def->values[i + 1].label = skin_labels[i];
        }

        def->values[num_skin_values + 1].value = NULL;
        def->values[num_skin_values + 1].label = NULL;
    }
}

// Called by D_DoomMain().
const char *LR_GetSkinsDir(void)
{
    return skins_dir;
}

const char *LR_GetContentDeh(void)
{
    return content.deh;
}

// Called by D_DoomMain(): savegames go to
// <save root>/savegames/<iwad>/ and, for a PWAD, to a subfolder named
// after it (so that the games of different PWADs are kept apart).
char *LR_GetSaveGameDir(const char *iwadname)
{
    char *topdir = M_StringJoin(lr_config_dir, "savegames", NULL);
    char *dir;
    char *result;

    M_MakeDirectory(topdir);

    dir = M_StringJoin(topdir, DIR_SEPARATOR_S, iwadname, NULL);
    M_MakeDirectory(dir);
    free(topdir);

    if (content.pwad != NULL)
    {
        char *subdir = M_StringJoin(dir, DIR_SEPARATOR_S,
                                    M_BaseName(content.pwad), NULL);
        M_MakeDirectory(subdir);
        free(dir);
        dir = subdir;
    }

    result = M_StringJoin(dir, DIR_SEPARATOR_S, NULL);
    free(dir);

    LR_Log(RETRO_LOG_INFO, "Savegames: %s\n", result);

    return result;
}

static void AddArg(const char *arg)
{
    myargv = I_Realloc(myargv, (myargc + 1) * sizeof(char *));
    myargv[myargc++] = M_StringDuplicate(arg);
}

static void BuildCommandLine(void)
{
    myargc = 0;
    myargv = NULL;

    AddArg("aycdoom");
    AddArg("-iwad");
    AddArg(content.iwad);

    if (content.pack != NULL)
    {
        AddArg("-pack");
        AddArg(content.pack);
    }

    if (content.pwad != NULL)
    {
        AddArg("-file");
        AddArg(content.pwad);
    }

    // The DEHACKED patch next to the WAD is no -deh: D_DoomMain() loads
    // it after the DEHACKED lumps (LR_GetContentDeh).
}

static const char *PlatformName(void)
{
#if defined(__ANDROID__)
    return "Android";
#elif defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#elif defined(__linux__)
    return "Linux";
#elif defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
    return "BSD";
#else
    return "RetroArch";
#endif
}

// ---------------------------------------------------------------------
// libretro API
// ---------------------------------------------------------------------

unsigned retro_api_version(void)
{
    return RETRO_API_VERSION;
}

void retro_set_environment(retro_environment_t cb)
{
    bool categories_supported = false;
    bool no_game = false;

    lr_environ_cb = cb;

    cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &no_game);

    // The skins are listed before the options are first set: a frontend
    // that is given other values later forgets a chosen value that the
    // first list did not have.
    {
        char *dir = SystemSkinsDir(cb, false);

        ListSkinValues(dir);
        free(dir);
    }

    libretro_set_core_options(cb, &categories_supported);
    LR_InputRegisterControls();
}

void retro_set_video_refresh(retro_video_refresh_t cb)
{
    video_cb = cb;
}

void retro_set_audio_sample(retro_audio_sample_t cb)
{
    audio_cb = cb;
}

void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb)
{
    audio_batch_cb = cb;
}

static retro_input_poll_t input_poll_cb;
static retro_input_state_t input_state_cb;

void retro_set_input_poll(retro_input_poll_t cb)
{
    input_poll_cb = cb;
    LR_InputSetCallbacks(input_poll_cb, input_state_cb);
}

void retro_set_input_state(retro_input_state_t cb)
{
    input_state_cb = cb;
    LR_InputSetCallbacks(input_poll_cb, input_state_cb);
}

void retro_get_system_info(struct retro_system_info *info)
{
    memset(info, 0, sizeof(*info));
    info->library_name = "AYCDoom";
#ifdef GIT_VERSION
    info->library_version = AYCDOOM_VERSION " (Crispy Doom " PACKAGE_VERSION ") " GIT_VERSION;
#else
    info->library_version = AYCDOOM_VERSION " (Crispy Doom " PACKAGE_VERSION ")";
#endif
    info->valid_extensions = "wad|iwad|pwad";
    info->need_fullpath = true;
    info->block_extract = false;
}

void retro_get_system_av_info(struct retro_system_av_info *info)
{
    GetAVInfo(info);
}

void retro_init(void)
{
    struct retro_log_callback logging;

    if (lr_environ_cb(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &logging))
    {
        log_cb = logging.log;
    }
    else
    {
        log_cb = NULL;
    }

    if (!lr_environ_cb(RETRO_ENVIRONMENT_GET_MESSAGE_INTERFACE_VERSION,
                       &message_interface_version))
    {
        message_interface_version = 0;
    }

    {
        bool dupe = false;
        can_dupe = lr_environ_cb(RETRO_ENVIRONMENT_GET_CAN_DUPE, &dupe) && dupe;
    }
}

void retro_deinit(void)
{
    LR_LimiterShutdown();
    LR_FreeContent(&content);
    free(save_root);
    save_root = NULL;
    free(autoload_root);
    autoload_root = NULL;
    lr_autoload_dir = NULL;
    free(skins_dir);
    skins_dir = NULL;
}

void retro_set_controller_port_device(unsigned port, unsigned device)
{
    LR_InputSetDevice(port, device);
}

// The game of the content: the shared code reads its variables.
static void SelectGame(const lr_game_t *game)
{
    lr_game = game;
    lr_leveltime = game->leveltime;
    lr_deh_section_types = game->deh_section_types;
    lr_deh_signatures = game->deh_signatures;
}

static void StartGame(void)
{
    lr_game->Main();
}

bool retro_load_game(const struct retro_game_info *game)
{
    enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_XRGB8888;
    char *search_dir = NULL;
    char error[512];
    boolean ok;

    if (game == NULL || game->path == NULL)
    {
        LR_Log(RETRO_LOG_ERROR, "No content: AYCDoom needs a WAD file.\n");
        return false;
    }

    if (game_ever_loaded)
    {
        LR_ShowMessage("AYCDoom: restart RetroArch to load other content.",
                       300);
        LR_Log(RETRO_LOG_ERROR, "Content can only be loaded once per "
                                "session of the core.\n");
        return false;
    }

    game_ever_loaded = true;

    if (!lr_environ_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &fmt))
    {
        LR_Log(RETRO_LOG_ERROR, "XRGB8888 is not supported.\n");
        return false;
    }

    // A PWAD from a compressed file was extracted to a temporary folder:
    // look for its IWAD next to the compressed file instead.
    {
        const struct retro_game_info_ext *ext = NULL;

        if (lr_environ_cb(RETRO_ENVIRONMENT_GET_GAME_INFO_EXT, &ext)
         && ext != NULL && ext->file_in_archive && ext->dir != NULL
         && ext->dir[0] != '\0')
        {
            search_dir = StripTrailingSeparators(ext->dir);
        }
    }

    // Which IWAD (and PWAD) to run: the IWAD of a PWAD from the folders
    // next to it, else from <system>/aycdoom.
    {
        const char *sys = NULL;
        char *system_dir = NULL;

        if (lr_environ_cb(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, &sys)
         && sys != NULL && sys[0] != '\0')
        {
            char *base = StripTrailingSeparators(sys);

            system_dir = M_StringJoin(base, DIR_SEPARATOR_S, "aycdoom", NULL);
            free(base);
        }

        ok = LR_ResolveContent(game->path, search_dir, system_dir, &content,
                               error, sizeof(error));
        free(system_dir);
    }
    free(search_dir);

    if (!ok)
    {
        LR_Log(RETRO_LOG_ERROR, "%s\n", error);
        LR_ShowMessage(error, 600);
        return false;
    }

    {
        static const lr_game_t *const games[] =
        {
            &lr_game_doom,       // LR_GAME_DOOM
            &lr_game_heretic,    // LR_GAME_HERETIC
            &lr_game_hexen,      // LR_GAME_HEXEN
            &lr_game_strife,     // LR_GAME_STRIFE
        };

        SelectGame(games[content.game]);
    }

    LR_Log(RETRO_LOG_INFO, "Game: %s\n", lr_game->title);

    // The controls of the game (L2: Run or Shift).
    LR_InputRegisterControls();
    LR_Log(RETRO_LOG_INFO, "IWAD: %s\n", content.iwad);

    if (content.pwad != NULL)
    {
        LR_Log(RETRO_LOG_INFO, "PWAD: %s\n", content.pwad);
    }

    if (content.deh != NULL)
    {
        LR_Log(RETRO_LOG_INFO, "DEHACKED: %s\n", content.deh);
    }

    // Configuration files and savegames live in the frontend's save
    // directory.
    save_root = GetSaveRoot();
    lr_config_dir = save_root;
    LR_Log(RETRO_LOG_INFO, "Configuration: %s\n", save_root);

    autoload_root = GetAutoloadRoot();
    lr_autoload_dir = autoload_root;
    LR_Log(RETRO_LOG_INFO, "Autoload: %s\n", autoload_root);

    // Skins: list them again if they are not where the option looked.
    skins_dir = GetSkinsDir();

    if (listed_skins_dir == NULL || strcmp(listed_skins_dir, skins_dir))
    {
        bool categories_supported;

        ListSkinValues(skins_dir);
        libretro_set_core_options(lr_environ_cb, &categories_supported);
    }

    LR_Log(RETRO_LOG_INFO, "Skins: %s (%d listed)\n", skins_dir,
           num_skin_values);

    // After the options were set again, if they were.
    ShowGameOptions(content.game);

    ReadCoreOptions(&options);
    LR_TimerInit(options.fps);
    LR_SoundSetSampleRate(options.sample_rate);

    BuildCommandLine();
    M_SetExeDir();

    crispy->sdlversion = "";
    crispy->platform = PlatformName();

    error_occurred = false;
    quit_requested = false;

    // "Boot Into Setup": crispy-doom-setup first, the game after it (the
    // games that have it).
    if (OptionEnabled("aycdoom_boot_setup") && lr_game->LeaveSetup != NULL)
    {
        LR_SetupSetContent(lr_game->name, content.iwad, content.pwad);

        if (!RunGuarded(LR_SetupStart))
        {
            LR_ShowMessage(error_occurred ? error_message
                                          : "Setup could not start.", 600);
            return false;
        }

        setup_running = true;
        setup_frame_count = 0;
        return true;
    }

    if (!RunGuarded(StartGame))
    {
        if (!error_occurred)
        {
            M_StringCopy(error_message, "The game quit while starting.",
                         sizeof(error_message));
        }

        LR_ShowMessage(error_message, 600);
        return false;
    }

    game_running = true;

    return true;
}

bool retro_load_game_special(unsigned game_type,
                             const struct retro_game_info *info,
                             size_t num_info)
{
    (void) game_type;
    (void) info;
    (void) num_info;
    return false;
}

static void RunExitFunctions(void)
{
    I_RunExitFuncs(false);
}

void retro_unload_game(void)
{
    EndEndoom();

    if (setup_running)
    {
        LR_SetupShutdown();
        setup_running = false;
    }

    if (game_running)
    {
        // Saves the configuration, among other things.
        RunGuarded(RunExitFunctions);
        game_running = false;
    }

    endoom_pending = false;
    LR_ResetFlatColors();
}

unsigned retro_get_region(void)
{
    return RETRO_REGION_NTSC;
}

static void RestartGame(void)
{
    lr_game->Restart();
}

// The game reads its own settings again (setup closes the content while
// the game waits behind it, which then saves them as it shuts down).
static void ReloadGameConfig(void)
{
    if (lr_game->ReloadConfig != NULL)
    {
        lr_game->ReloadConfig();
    }
}

// "Boot Into Setup": a reset brings setup back in front of the game,
// which waits behind it (it cannot start twice) and starts again from
// what was chosen there.
static void ReturnToSetup(void)
{
    struct retro_game_geometry geometry;

    LR_InputEnterSetup();

    if (!RunGuarded(lr_game->EnterSetup))
    {
        GameEnded();
        return;
    }

    LR_SetupSetContent(lr_game->name, content.iwad, content.pwad);

    if (!RunGuarded(LR_SetupStart))
    {
        LR_ShowMessage(error_occurred ? error_message
                                      : "Setup could not start.", 600);
        RunGuarded(ReloadGameConfig);
        lr_environ_cb(RETRO_ENVIRONMENT_SHUTDOWN, NULL);
        return;
    }

    setup_running = true;
    setup_frame_count = 0;

    GetSetupGeometry(&geometry);
    lr_environ_cb(RETRO_ENVIRONMENT_SET_GEOMETRY, &geometry);
}

void retro_reset(void)
{
    if (setup_running || !game_running || quit_scheduled)
    {
        return;
    }

    if (OptionEnabled("aycdoom_boot_setup") && lr_game->EnterSetup != NULL)
    {
        ReturnToSetup();
        return;
    }

    LR_InputReset();

    if (!RunGuarded(RestartGame))
    {
        GameEnded();
    }
}

static boolean options_changed = false;

static void RunOneFrame(void)
{
    if (options_changed)
    {
        options_changed = false;
        ApplyOptionChanges();
    }

    if (quit_scheduled)
    {
        // The game is frozen while the quit sound plays.
        if (quit_delay_frames == 0)
        {
            I_Quit();
        }

        --quit_delay_frames;
        return;
    }

    // Settings waiting for the end of a frame (m_crispy.c).
    if (lr_game->StartFrame != NULL)
    {
        lr_game->StartFrame();
    }

    LR_TimerAdvanceFrame();
    lr_game->RunFrame();
}

static void OutputVideo(void)
{
    static uint32_t black_frame[ORIGWIDTH * ORIGHEIGHT];
    const uint32_t *pixels;
    unsigned width, height;
    size_t pitch;

    if (LR_VideoGeometryChanged())
    {
        struct retro_game_geometry geometry;

        LR_VideoGetGeometry(&geometry);
        lr_environ_cb(RETRO_ENVIRONMENT_SET_GEOMETRY, &geometry);
    }

    if (LR_VideoTakeFrame(&pixels, &width, &height, &pitch))
    {
        video_cb(pixels, width, height, pitch);
    }
    else if (LR_VideoLastFrame(&pixels, &width, &height, &pitch))
    {
        // No new frame (no tic ran, or the game is frozen).
        video_cb(can_dupe ? NULL : pixels, width, height, pitch);
    }
    else
    {
        video_cb(black_frame, ORIGWIDTH, ORIGHEIGHT,
                 ORIGWIDTH * sizeof(uint32_t));
    }
}

static void OutputAudio(boolean silent)
{
    static int16_t buffer[2 * 4096];
    const unsigned rate = LR_SoundGetSampleRate();
    const unsigned fps = LR_TimerGetFPS();
    unsigned frames;
    unsigned done = 0;

    // Spread the samples evenly: rate / fps is not always a whole number.
    frames = (unsigned) (((audio_frame_count + 1) * rate) / fps
                         - (audio_frame_count * rate) / fps);
    ++audio_frame_count;

    while (done < frames)
    {
        unsigned n = frames - done;
        size_t written = 0;

        if (n > 4096)
        {
            n = 4096;
        }

        if (silent)
        {
            memset(buffer, 0, sizeof(int16_t) * 2 * n);
        }
        else
        {
            LR_SoundRender(buffer, n);
        }

        while (written < n)
        {
            size_t result = audio_batch_cb(buffer + 2 * written, n - written);

            if (result == 0)
            {
                break;
            }

            written += result;
        }

        done += n;
    }
}

// ---------------------------------------------------------------------
// Setup ("Boot Into Setup")
// ---------------------------------------------------------------------

// Options changed while setup is shown: the game has not started, only
// the framerate and the sample rate matter now (the others are applied
// when the game starts).
static void SetupOptionChanges(void)
{
    core_options_t o;
    boolean av_changed = false;

    // The game waits behind setup: it applies them when it starts again.
    if (game_running)
    {
        return;
    }

    ReadCoreOptions(&o);

    if (o.fps != options.fps)
    {
        LR_TimerInit(o.fps);
        LR_LimiterReset();
        av_changed = true;
    }

    if (o.sample_rate != options.sample_rate)
    {
        LR_SoundSetSampleRate(o.sample_rate);
        av_changed = true;
    }

    options = o;

    if (av_changed)
    {
        struct retro_system_av_info info;

        GetAVInfo(&info);
        lr_environ_cb(RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO, &info);
        audio_frame_count = 0;
    }
}

static int setup_status;

static void RunSetupGUI(void)
{
    setup_status = LR_SetupRunFrame();
}

static lr_warp_t setup_warp;
static boolean setup_warp_chosen;

static void LeaveSetup(void)
{
    if (lr_game->LeaveSetup != NULL)
    {
        lr_game->LeaveSetup(setup_warp_chosen ? &setup_warp : NULL);
    }
}

// The game waited behind setup (a reset): it reads the configuration
// setup saved, and starts again from setup's choice.
static void ResumeGameAfterSetup(void)
{
    struct retro_system_av_info info;

    setup_warp_chosen = LR_SetupGetWarp(&setup_warp);
    LR_SetupShutdown();
    setup_running = false;
    LR_InputTakeHeldState();

    // The core options that changed while setup ran.
    options_changed = true;

    if (!RunGuarded(LeaveSetup))
    {
        GameEnded();
    }

    GetAVInfo(&info);
    lr_environ_cb(RETRO_ENVIRONMENT_SET_GEOMETRY, &info.geometry);
    LR_VideoGeometryChanged();
}

// The user chose "Save parameters and launch DOOM": start the game with
// the configuration that setup saved.
static void LaunchGameAfterSetup(void)
{
    struct retro_system_av_info info;

    if (game_running)
    {
        ResumeGameAfterSetup();
        return;
    }

    setup_warp_chosen = LR_SetupGetWarp(&setup_warp);

    LR_SetupShutdown();
    setup_running = false;

    // The game starts at the time it would have started without setup.
    LR_TimerInit(options.fps);
    LR_InputTakeHeldState();

    // Level Warp: -warp, -skill, -timer and the monster options (DOOM).
    // Otherwise the game starts from setup's choice once it has started
    // (at the title screen), as after a reset: a demo to record or
    // replay, the other games' Level Warp.
    {
        const int first = myargc;
        int i;

        if (setup_warp_chosen && LR_SetupAddLaunchArgs(AddArg))
        {
            setup_warp_chosen = false;
        }

        for (i = first; i < myargc; ++i)
        {
            LR_Log(RETRO_LOG_INFO, "Level warp argument: %s\n", myargv[i]);
        }
    }

    error_occurred = false;
    quit_requested = false;

    if (!RunGuarded(StartGame))
    {
        if (!error_occurred)
        {
            M_StringCopy(error_message, "The game quit while starting.",
                         sizeof(error_message));
        }

        LR_ShowMessage(error_message, 600);
        lr_environ_cb(RETRO_ENVIRONMENT_SHUTDOWN, NULL);
        return;
    }

    game_running = true;

    if (setup_warp_chosen && !RunGuarded(LeaveSetup))
    {
        GameEnded();
        return;
    }

    // The picture size of the game is not that of setup.
    GetAVInfo(&info);
    lr_environ_cb(RETRO_ENVIRONMENT_SET_GEOMETRY, &info.geometry);
    LR_VideoGeometryChanged();
}

// Setup closes the content while the game waits behind it: the game's own
// settings again, which it saves when it shuts down.
static void QuitBehindSetup(void)
{
    if (game_running)
    {
        RunGuarded(ReloadGameConfig);
    }
}

static void RunSetupFrame(void)
{
    unsigned ms = (unsigned) ((uint64_t) setup_frame_count * 1000
                              / LR_TimerGetFPS());
    boolean ok;

    ++setup_frame_count;

    if (options_changed)
    {
        options_changed = false;
        SetupOptionChanges();
    }

    LR_InputPollSetup(ms);
    TXT_LR_SetTime(ms);

    setup_status = LR_SETUP_RUNNING;
    ok = RunGuarded(RunSetupGUI);

    video_cb(TXT_LR_GetFramebuffer(), TXT_LR_SCREEN_WIDTH,
             TXT_LR_SCREEN_HEIGHT, TXT_LR_SCREEN_WIDTH * sizeof(uint32_t));
    OutputAudio(true);

    if (!ok)
    {
        // I_Error() in setup.
        setup_running = false;
        LR_ShowMessage(error_occurred ? error_message : "Setup ended.", 600);
        QuitBehindSetup();
        lr_environ_cb(RETRO_ENVIRONMENT_SHUTDOWN, NULL);
    }
    else if (setup_status == LR_SETUP_LAUNCH)
    {
        LaunchGameAfterSetup();
    }
    else if (setup_status == LR_SETUP_QUIT)
    {
        LR_SetupShutdown();
        setup_running = false;
        QuitBehindSetup();
        lr_environ_cb(RETRO_ENVIRONMENT_SHUTDOWN, NULL);
    }
}

void retro_run(void)
{
    bool updated = false;

    if (lr_environ_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &updated)
     && updated)
    {
        options_changed = true;
    }

    // Hold the framerate if the frontend does not (before reading input,
    // so that the input is as fresh as possible).
    LR_LimiterFrame();

    if (setup_running)
    {
        RunSetupFrame();
        return;
    }

    if (endoom_running)
    {
        RunEndoomFrame();
        return;
    }

    if (!game_running)
    {
        OutputVideo();
        OutputAudio(true);
        return;
    }

    LR_InputPoll();

    if (!RunGuarded(RunOneFrame))
    {
        GameEnded();
        OutputVideo();
        OutputAudio(true);
        return;
    }

    OutputVideo();
    OutputAudio(false);

    // A demo of Setup's "Record a demo" or "Replay a demo" is over: back
    // to setup.
    if (lr_game->DemoEnded != NULL && lr_game->DemoEnded()
     && !quit_scheduled)
    {
        ReturnToSetup();
    }
}

size_t retro_serialize_size(void)
{
    return 0;
}

bool retro_serialize(void *data, size_t size)
{
    (void) data;
    (void) size;
    return false;
}

bool retro_unserialize(const void *data, size_t size)
{
    (void) data;
    (void) size;
    return false;
}

void retro_cheat_reset(void)
{
}

void retro_cheat_set(unsigned index, bool enabled, const char *code)
{
    (void) index;
    (void) enabled;
    (void) code;
}

void *retro_get_memory_data(unsigned id)
{
    (void) id;
    return NULL;
}

size_t retro_get_memory_size(unsigned id)
{
    (void) id;
    return 0;
}

// The demo lumps (lr_private.h).
const char *LR_DemoName(int n)
{
    static char name[9];

    // a lump name has eight letters at most: DEMO9999 is the last
    if (n < 1 || n > 9999)
    {
        return NULL;
    }

    M_snprintf(name, sizeof(name), "demo%d", n);
    return DEH_String(name);
}

int LR_DemoLength(const char *name)
{
    const lumpindex_t lump = name != NULL ? W_CheckNumForName(name) : -1;

    return lump < 0 ? -1 : W_LumpLength(lump);
}
