//
// Copyright(C) 1993-1996 Id Software, Inc.
// Copyright(C) 2005-2014 Simon Howard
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
// DESCRIPTION:  none
//



#include <string.h>
#include <stdlib.h>
#include <math.h>

#include "doomdef.h" 
#include "doomkeys.h"
#include "doomstat.h"

#include "deh_main.h"
#include "deh_misc.h"
#include "deh_bexpars.h" // [crispy] bex_pars[]

#include "z_zone.h"
#include "f_finale.h"
#include "m_argv.h"
#include "m_controls.h"
#include "m_misc.h"
#include "m_menu.h"
#include "m_random.h"
#include "i_joystick.h"
#include "i_system.h"
#include "i_timer.h"
#include "i_input.h"
#include "i_swap.h"
#include "i_video.h"

#include "p_setup.h"
#include "p_saveg.h"
#include "p_extsaveg.h"
#include "p_tick.h"

#include "d_main.h"

#include "wi_stuff.h"
#include "hu_stuff.h"
#include "st_stuff.h"
#include "am_map.h"
#include "statdump.h"

// Needs access to LFB.
#include "v_video.h"

#include "w_wad.h"

#include "p_local.h" 

#include "s_sound.h"

// Data.
#include "dstrings.h"
#include "sounds.h"

// SKY handling - still the wrong place.
#include "r_data.h"
#include "r_sky.h"



#include "g_game.h"
#include "v_trans.h" // [crispy] colored "always run" message

#include "deh_main.h" // [crispy] for demo footer
#include "memio.h"

#include "d_pwad.h" // [crispy] kex secret level

#ifdef __LIBRETRO__
#include "d_split.h"
#include "lr_private.h"
#endif

#define SAVEGAMESIZE	0x2c000

void	G_ReadDemoTiccmd (ticcmd_t* cmd); 
void	G_WriteDemoTiccmd (ticcmd_t* cmd); 
void	G_PlayerReborn (int player); 
 
void	G_DoReborn (int playernum); 
#ifdef __LIBRETRO__
static void G_WaitingPlayerSpawns (int playernum); // [AYCDoom]
#endif
 
void	G_DoLoadLevel (void); 
void	G_DoNewGame (void); 
void	G_DoCompleted (void); 
void	G_DoVictory (void); 
void	G_DoWorldDone (void); 
void	G_DoSaveGame (void); 
 
// Gamestate the last time G_Ticker was called.

gamestate_t     oldgamestate; 
 
gameaction_t    gameaction; 
gamestate_t     gamestate; 
skill_t         gameskill; 
boolean		respawnmonsters;
int             gameepisode; 
int             gamemap; 

// If non-zero, exit the level after this number of minutes.

int             timelimit;

#ifdef __LIBRETRO__
// [AYCDoom] Level Warp's frag limit: a deathmatch level ends when a player
// has as many frags (p_spec.c), 0 for none. No demo has one.
int             fraglimit;

boolean G_FragLimitReached (void)
{
    int i, j;

    if (fraglimit <= 0 || !deathmatch || demoplayback || demorecording)
    {
	return false;
    }

    // (the frags of the status bar: their own deaths taken off)
    for (i = 0; i < MAXPLAYERS; i++)
    {
	int frags = 0;

	if (!playeringame[i])
	{
	    continue;
	}

	for (j = 0; j < MAXPLAYERS; j++)
	{
	    frags += j != i ? players[i].frags[j] : -players[i].frags[j];
	}

	if (frags >= fraglimit)
	{
	    return true;
	}
    }

    return false;
}
#endif

boolean         paused; 
boolean         sendpause;             	// send a pause event next tic 
boolean         sendsave;             	// send a save event next tic 
boolean         usergame;               // ok to save / end game 
 
boolean         timingdemo;             // if true, exit with report on completion 
boolean         nodrawers;              // for comparative timing purposes 
int             starttime;          	// for comparative timing purposes  	 
 
boolean         viewactive; 
 
int             deathmatch;           	// only if started as net death 
boolean         netgame;                // only true if packets are broadcast 
boolean         playeringame[MAXPLAYERS]; 
player_t        players[MAXPLAYERS]; 

boolean         turbodetected[MAXPLAYERS];
 
int             consoleplayer;          // player taking events and displaying 
int             displayplayer;          // view being displayed 
int             levelstarttic;          // gametic at level start 
int             totalkills, totalitems, totalsecret;    // for intermission 
int             maxkilldiscount;        // [crispy] discount spawned and resurrected monsters
int             environmentkills;       // [crispy] monster kills in netgame not attributed to any player
int             totalleveltimes;        // [crispy] CPhipps - total time for all completed levels
int             demostarttic;           // [crispy] fix revenant internal demo bug
 
char           *demoname;
const char     *orig_demoname; // [crispy] the name originally chosen for the demo, i.e. without "-00000"
boolean         demorecording; 
boolean         longtics;               // cph's doom 1.91 longtics hack
boolean         lowres_turn;            // low resolution turning for longtics

#ifdef __LIBRETRO__
// [AYCDoom] "Shorttic Turning" core option: low resolution turning (as
// -shorttics) whether a vanilla demo is recorded or not.
boolean         shorttics_turning;
#define LOWRES_TURN (lowres_turn || shorttics_turning)
#else
#define LOWRES_TURN lowres_turn
#endif
boolean         demoplayback; 
boolean		netdemo; 
byte*		demobuffer;
byte*		demo_p;
byte*		demoend; 
boolean         singledemo;            	// quit after playing a demo from cmdline 
 
boolean         precache = true;        // if true, load all graphics at start 

boolean         testcontrols = false;    // Invoked by setup to test controls
int             testcontrols_mousespeed;
 

 
wbstartstruct_t wminfo;               	// parms for world map / intermission 
 
byte		consistancy[MAXPLAYERS][BACKUPTICS]; 

#ifdef __LIBRETRO__
// [AYCDoom] local multiplayer (d_split.h)
int             local_players = 1;
int             local_gamemode = 0;
int             localplayers = 1;

// G_DoNewGame() keeps the players of the game in progress (restarting or
// skipping a level), unless the menu started a new game.
static boolean  newgame_keepplayers;

// The demos of Setup's "Record a demo" and "Replay a demo": the file being
// replayed (Z_Malloc'ed, the demo buffer then), and the end of the demo,
// after which the core goes back to setup.
static byte    *demo_file_buffer;
static int      demo_file_length;
static boolean  demo_is_file;           // the demo playing is that file
static boolean  demo_to_setup;
static boolean  demo_limit_reached;     // "Vanilla Demo Limit" ended it
static int      demo_max_size;          // the original's demo buffer

// The end of the demo that plays: one that stops short of its end marker
// ends there (G_ReadDemoTiccmd), rather than reading on past it.
static byte    *demo_play_end;

// What the original could not play back of the demo being recorded: a
// toast for each, once per demo (G_NotVanillaInDemo).
#define MAX_DEMO_WARNINGS 16
static const char *demo_warnings[MAX_DEMO_WARNINGS];
static int      num_demo_warnings;

static void G_RecordNewDemo (int numplayers);
#endif
 
#define MAXPLMOVE		(forwardmove[1]) 
 
#define TURBOTHRESHOLD	0x32

fixed_t         forwardmove[2] = {0x19, 0x32}; 
fixed_t         sidemove[2] = {0x18, 0x28}; 
fixed_t         angleturn[3] = {640, 1280, 320};    // + slow turn 

static int *weapon_keys[] = {
    &key_weapon1,
    &key_weapon2,
    &key_weapon3,
    &key_weapon4,
    &key_weapon5,
    &key_weapon6,
    &key_weapon7,
    &key_weapon8
};

// Set to -1 or +1 to switch to the previous or next weapon.

static int next_weapon = 0;

// Used for prev/next weapon keys.

static const struct
{
    weapontype_t weapon;
    weapontype_t weapon_num;
} weapon_order_table[] = {
    { wp_fist,            wp_fist },
    { wp_chainsaw,        wp_fist },
    { wp_pistol,          wp_pistol },
    { wp_shotgun,         wp_shotgun },
    { wp_supershotgun,    wp_shotgun },
    { wp_chaingun,        wp_chaingun },
    { wp_missile,         wp_missile },
    { wp_plasma,          wp_plasma },
    { wp_bfg,             wp_bfg }
};

#define SLOWTURNTICS	6 
 
#define NUMKEYS		256 
#define MAX_JOY_BUTTONS 20

static boolean  gamekeydown[NUMKEYS]; 
static int      turnheld;		// for accelerative turning 

#ifdef __LIBRETRO__
// [AYCDoom] The turning speed of the turn keys and buttons and of the
// D-pad: angleturn[] times their sensitivity when walking or when running
// (10 is Doom's speed).
static int ArrowTurn (int tspeed, int speed)
{
    return angleturn[tspeed] * (speed ? arrowturn_sensitivity_run
                                      : arrowturn_sensitivity) / 10;
}

// [AYCDoom] Player 1's automap is open: the previous and next weapon
// buttons zoom it and the fire buttons toggle its follow mode
// (AM_Responder); they do not change weapons or fire.
static boolean AutomapTakesButtons (void)
{
    if (gamestate != GS_LEVEL)
    {
        return false;
    }

    return D_SplitActive() ? D_SplitAutomapOpen(D_SplitFirstPlayer())
                           : automapactive;
}

// [AYCDoom] ... and not following the player, the left stick and the
// D-pad pan it instead of moving the player.
static boolean PadPansAutomap (void)
{
    return AutomapTakesButtons()
        && !AM_SplitFollowing(D_SplitActive() ? D_SplitFirstPlayer()
                                              : consoleplayer);
}

// [AYCDoom] Quick turn ("Double-Tap for 180 Turn" core option): a turn key
// or D-pad direction pressed twice within quickturn_window ms ("Double-Tap
// Sensitivity") turns the player around that way, over QUICKTURN_TICS tics
// (8192 angle units a tic, whole steps of the original's demo turning, so
// demos record it exactly). The turning stick pushed sideways twice counts
// too, within the same time.
#define QUICKTURN_TICS     4

boolean quickturn_enabled = true;
int quickturn_window = 200;

// The turning stick past STICKTAP_THRESHOLD of its throw is pressed that
// way, and let go once back under it.
#define STICKTAP_THRESHOLD (FRACUNIT / 2)

static int quickturn[MAXPLAYERS];      // tics left: > 0 left, < 0 right
static int lasttap_dir[MAXPLAYERS];    // the last press: 1 left, -1 right
static int lasttap_time[MAXPLAYERS];

static void ClearQuickTurns (void)
{
    memset(quickturn, 0, sizeof(quickturn));
    memset(lasttap_dir, 0, sizeof(lasttap_dir));
}

// A turn key or D-pad direction pressed (dir 1 left, -1 right), or the
// turning stick pushed that way; strafing, it strafes instead.
static void TurnTap (int playernum, int dir, boolean strafing)
{
    const int now = I_GetTimeMS();
    boolean pans;

    if (playernum < 0 || playernum >= MAXPLAYERS)
    {
        return;
    }

    // (not while the D-pad pans the player's automap)
    if (D_SplitActive())
    {
        pans = D_SplitAutomapOpen(playernum) && !AM_SplitFollowing(playernum);
    }
    else
    {
        pans = automapactive && !AM_SplitFollowing(playernum);
    }

    if (!quickturn_enabled
     || strafing || pans || gamestate != GS_LEVEL || menuactive
     || demoplayback || players[playernum].mo == NULL)
    {
        lasttap_dir[playernum] = 0;
        return;
    }

    if (lasttap_dir[playernum] == dir
     && now - lasttap_time[playernum] <= quickturn_window)
    {
        if (quickturn[playernum] == 0)
        {
            quickturn[playernum] = dir * QUICKTURN_TICS;
        }

        lasttap_dir[playernum] = 0;
    }
    else
    {
        lasttap_dir[playernum] = dir;
        lasttap_time[playernum] = now;
    }
}

void G_TurnTap (int playernum, int dir, boolean strafing)
{
    TurnTap(playernum, dir, strafing);
}

// The turning stick of a player at turn (-FRACUNIT left to FRACUNIT
// right); *side: which way it is pressed (1 left, -1 right, 0 not).
void G_StickTurnTap (int playernum, int *side, fixed_t turn,
                     boolean strafing)
{
    const int dir = turn < -STICKTAP_THRESHOLD ? 1
                  : turn > STICKTAP_THRESHOLD ? -1 : 0;

    if (dir != *side)
    {
        *side = dir;

        if (dir != 0)
        {
            TurnTap(playernum, dir, strafing);
        }
    }
}

// This tic's part of a quick turn under way, in angleturn units.
static int QuickTurnStep (int playernum)
{
    const int step = (ANG180 >> FRACBITS) / QUICKTURN_TICS;

    if (quickturn[playernum] > 0)
    {
        quickturn[playernum]--;
        return step;
    }
    else if (quickturn[playernum] < 0)
    {
        quickturn[playernum]++;
        return -step;
    }

    return 0;
}

// [AYCDoom] The Turn 180 button (R3) of a player (0: player 1): the quick
// turn of a double tap, to the left, whether "Double-Tap for 180 Turn" is
// on or not, and while strafing too.
void G_Turn180 (int playernum)
{
    if (playernum == 0)
    {
        playernum = consoleplayer;
    }

    if (playernum < 0 || playernum >= MAXPLAYERS
     || gamestate != GS_LEVEL || menuactive || demoplayback
     || players[playernum].mo == NULL)
    {
        return;
    }

    if (quickturn[playernum] == 0)
    {
        quickturn[playernum] = QUICKTURN_TICS;
    }

    lasttap_dir[playernum] = 0;
}

// [AYCDoom] Always Run on SR50 ("Always Run" core option): running, the
// strafing of a tic that does not turn goes up to MAXPLMOVE (50) from the
// running sidemove (40), as vanilla's Strafe On with a strafe key does
// (SR50). A tic that turns keeps the running sidemove: vanilla's Strafe On
// turns no key, mouse or joystick, so no vanilla control turns and strafes
// past 40 in the same tic.
boolean always_run_sr50 = false;

static int SR50Side (int side, boolean running, boolean turning)
{
    if (!always_run_sr50 || !running || turning)
    {
        return side;
    }

    return side * MAXPLMOVE / sidemove[1];
}
#endif
static int      lookheld;		// [crispy] for accelerative looking
 
static boolean  mousearray[MAX_MOUSE_BUTTONS + 1];
static boolean *mousebuttons = &mousearray[1];  // allow [-1]

// mouse values are used once 
int             mousex;
int             mousey;         

// [crispy] for rounding error
typedef struct carry_s
{
    double angle;
    double pitch;
    double side;
    double vert;
} carry_t;

static carry_t prevcarry;
static carry_t carry;

static int      dclicktime;
static boolean  dclickstate;
static int      dclicks; 
static int      dclicktime2;
static boolean  dclickstate2;
static int      dclicks2;

// joystick values are repeated 
static int      joyxmove;
static int      joyymove;
static int      joystrafemove;
static int      joylook; // [crispy]
static boolean  joyarray[MAX_JOY_BUTTONS + 1]; 
static boolean *joybuttons = &joyarray[1];		// allow [-1] 
 
static char     savename[256]; // [crispy] moved here, made static
static int      savegameslot; 
static char     savedescription[32]; 
 
static ticcmd_t basecmd; // [crispy]

#define	BODYQUESIZE	32

mobj_t*		bodyque[BODYQUESIZE]; 
int		bodyqueslot; 
 
int             vanilla_savegame_limit = 1;
int             vanilla_demo_limit = 1;

// [crispy] store last cmd to track joins
static ticcmd_t* last_cmd = NULL;
 
int G_CmdChecksum (ticcmd_t* cmd) 
{ 
    size_t		i;
    int		sum = 0; 
	 
    for (i=0 ; i< sizeof(*cmd)/4 - 1 ; i++) 
	sum += ((int *)cmd)[i]; 
		 
    return sum; 
} 

#ifdef __LIBRETRO__
// [AYCDoom] for any local player
static boolean WeaponSelectableFor(const player_t *player, weapontype_t weapon);
static int G_NextWeaponFor(const player_t *player, int direction);

static int G_NextWeapon(int direction)
{
    return G_NextWeaponFor(&players[consoleplayer], direction);
}

static boolean WeaponSelectableFor(const player_t *player, weapontype_t weapon)
#else
static boolean WeaponSelectable(weapontype_t weapon)
#endif
{
    // Can't select the super shotgun in Doom 1.

    if (weapon == wp_supershotgun && !crispy->havessg)
    {
        return false;
    }

    // These weapons aren't available in shareware.

    if ((weapon == wp_plasma || weapon == wp_bfg)
     && gamemission == doom && gamemode == shareware)
    {
        return false;
    }

#ifndef __LIBRETRO__
    const player_t *const player = &players[consoleplayer];
#endif

    // Can't select a weapon if we don't own it.

    if (!player->weaponowned[weapon])
    {
        return false;
    }

    // Can't select the fist if we have the chainsaw, unless
    // we also have the berserk pack.

    if (weapon == wp_fist
     && player->weaponowned[wp_chainsaw]
     && !player->powers[pw_strength])
    {
        return false;
    }

    return true;
}

#ifdef __LIBRETRO__
static int G_NextWeaponFor(const player_t *player, int direction)
#else
static int G_NextWeapon(int direction)
#endif
{
    weapontype_t weapon;
    int start_i, i;
#ifndef __LIBRETRO__
    const player_t *const player = &players[consoleplayer];
#endif

    // Find index in the table.

    if (player->pendingweapon == wp_nochange)
    {
        weapon = player->readyweapon;
    }
    else
    {
        weapon = player->pendingweapon;
    }

    for (i=0; i<arrlen(weapon_order_table); ++i)
    {
        if (weapon_order_table[i].weapon == weapon)
        {
            break;
        }
    }

    // The current weapon must be present in weapon_order_table
    // otherwise something has gone terribly wrong
    if (i >= arrlen(weapon_order_table)) {
        I_Error("Internal error: weapon %d not present in weapon_order_table", weapon);
    }

    // Switch weapon. Don't loop forever.
    start_i = i;
    do
    {
        i += direction;
        i = (i + arrlen(weapon_order_table)) % arrlen(weapon_order_table);
#ifdef __LIBRETRO__
    } while (i != start_i && !WeaponSelectableFor(player, weapon_order_table[i].weapon));
#else
    } while (i != start_i && !WeaponSelectable(weapon_order_table[i].weapon));
#endif

    return weapon_order_table[i].weapon_num;
}

// [crispy] holding down the "Run" key may trigger special behavior,
// e.g. quick exit, clean screenshots, resurrection from savegames
boolean speedkeydown (void)
{
    return (key_speed < NUMKEYS && gamekeydown[key_speed]) ||
           (joybspeed < MAX_JOY_BUTTONS && joybuttons[joybspeed]) ||
           (mousebspeed < MAX_MOUSE_BUTTONS && mousebuttons[mousebspeed]);
}

// [crispy] for carrying rounding error
static int CarryError(double value, const double *prevcarry, double *carry)
{
    const double desired = value + *prevcarry;
    const int actual = lround(desired);
    *carry = desired - actual;

    return actual;
}

static short CarryAngle(double angle)
{
    if (LOWRES_TURN && abs(angle + prevcarry.angle) < 128)
    {
        carry.angle = angle + prevcarry.angle;
        return 0;
    }
    else
    {
        return CarryError(angle, &prevcarry.angle, &carry.angle);
    }
}

static short CarryPitch(double pitch)
{
    return CarryError(pitch, &prevcarry.pitch, &carry.pitch);
}

static int CarryMouseVert(double vert)
{
    return CarryError(vert, &prevcarry.vert, &carry.vert);
}

static int CarryMouseSide(double side)
{
    const double desired = side + prevcarry.side;
    const int actual = lround(side * 0.5) * 2; // Even values only.
    carry.side = desired - actual;
    return actual;
}

static double CalcMouseAngle(int mousex)
{
    if (!mouseSensitivity)
        return 0.0;

    return (I_AccelerateMouse(mousex) * (mouseSensitivity + 5) * 8 / 10);
}

static double CalcMouseSide(int mousex)
{
    if (!mouseSensitivity_x2)
        return 0.0;

    return (I_AccelerateMouse(mousex) * (mouseSensitivity_x2 + 5) * 2 / 10);
}

static double CalcMouseVert(int mousey)
{
    if (!mouseSensitivity_y)
        return 0.0;

    return (I_AccelerateMouseY(mousey) * (mouseSensitivity_y + 5) / 10);
}

//
// G_BuildTiccmd
// Builds a ticcmd from all of the available inputs
// or reads it from the demo buffer. 
// If recording a demo, write it out 
// 
void G_BuildTiccmd (ticcmd_t* cmd, int maketic) 
{ 
    int		i; 
    boolean	strafe;
    boolean	bstrafe; 
    int		speed;
    int		tspeed; 
    int		lspeed;
    int		angle = 0; // [crispy]
    short	mousex_angleturn; // [crispy]
#ifdef __LIBRETRO__
    boolean	turnleft, turnright; // [AYCDoom] keys, mouse buttons, D-pad
    boolean	padpans;
    int		quickstep;
#endif
    int		forward;
    int		side;
    int		look;
    player_t *const player = &players[consoleplayer];
    static char playermessage[48];

    // [crispy] For fast polling.
    G_PrepTiccmd();
    memcpy(cmd, &basecmd, sizeof(*cmd));
    memset(&basecmd, 0, sizeof(ticcmd_t));

    cmd->consistancy = 
	consistancy[consoleplayer][maketic%BACKUPTICS]; 
 
    strafe = gamekeydown[key_strafe] || mousebuttons[mousebstrafe] 
	|| joybuttons[joybstrafe]; 

    // fraggle: support the old "joyb_speed = 31" hack which
    // allowed an autorun effect

    // [crispy] when "always run" is active,
    // pressing the "run" key will result in walking
    speed = (key_speed >= NUMKEYS
         || joybspeed >= MAX_JOY_BUTTONS);
    speed ^= speedkeydown();
 
    forward = side = look = 0;
    
#ifdef __LIBRETRO__
    // the D-pad pans the automap instead (AM_Responder), with the left stick
    padpans = PadPansAutomap();

    if (padpans)
    {
        joyymove = joystrafemove = 0;
    }

    turnleft = gamekeydown[key_left] || mousebuttons[mousebturnleft]
            || (!padpans && joybuttons[joybturnleft]);
    turnright = gamekeydown[key_right] || mousebuttons[mousebturnright]
             || (!padpans && joybuttons[joybturnright]);

    // a quick turn under way: no other arrow or stick turning
    quickstep = QuickTurnStep(consoleplayer);

    if (quickstep)
    {
        angle += quickstep;
        turnleft = turnright = false;
        joyxmove = 0;
    }
#endif

    // use two stage accelerative turning
    // on the keyboard and joystick
    if (joyxmove < 0
	|| joyxmove > 0  
#ifdef __LIBRETRO__
	|| turnleft || turnright)
#else
	|| gamekeydown[key_right]
	|| gamekeydown[key_left]
	|| mousebuttons[mousebturnright]
	|| mousebuttons[mousebturnleft])
#endif
	turnheld += ticdup; 
    else 
	turnheld = 0; 

    if (turnheld < SLOWTURNTICS) 
	tspeed = 2;             // slow turn 
    else 
	tspeed = speed;
    
    // [crispy] use two stage accelerative looking
    if (gamekeydown[key_lookdown] || gamekeydown[key_lookup])
    {
        lookheld += ticdup;
    }
    else
    {
        lookheld = 0;
    }
    if (lookheld < SLOWTURNTICS)
    {
        lspeed = 1;
    }
    else
    {
        lspeed = 2;
    }

    // [crispy] add quick 180° reverse
    if (gamekeydown[key_reverse] || mousebuttons[mousebreverse])
    {
        angle += ANG180 >> FRACBITS;
        gamekeydown[key_reverse] = false;
        mousebuttons[mousebreverse] = false;
    }

    // [crispy] toggle "always run"
    if (gamekeydown[key_toggleautorun])
    {
        static int joybspeed_old = 2;

        if (joybspeed >= MAX_JOY_BUTTONS)
        {
            joybspeed = joybspeed_old;
        }
        else
        {
            joybspeed_old = joybspeed;
            joybspeed = MAX_JOY_BUTTONS;
        }

        M_snprintf(playermessage, sizeof(playermessage), "ALWAYS RUN %s%s",
            crstr[CR_GREEN],
            (joybspeed >= MAX_JOY_BUTTONS) ? "ON" : "OFF");
        player->message = playermessage;
        S_StartSoundOptional(NULL, sfx_mnusli, sfx_swtchn); // [NS] Optional menu sounds.

        gamekeydown[key_toggleautorun] = false;
    }

    // [crispy] Toggle vertical mouse movement
    if (gamekeydown[key_togglenovert])
    {
        novert = !novert;

        M_snprintf(playermessage, sizeof(playermessage),
            "vertical mouse movement %s%s",
            crstr[CR_GREEN],
            !novert ? "ON" : "OFF");
        player->message = playermessage;
        S_StartSoundOptional(NULL, sfx_mnusli, sfx_swtchn); // [NS] Optional menu sounds.

        gamekeydown[key_togglenovert] = false;
    }

    // [crispy] extra high precision IDMYPOS variant, updates for 10 seconds
    if (player->powers[pw_mapcoords])
    {
        M_snprintf(playermessage, sizeof(playermessage),
            "X=%.10f Y=%.10f A=%d",
            (double)player->mo->x/FRACUNIT,
            (double)player->mo->y/FRACUNIT,
            player->mo->angle >> 24);
        player->message = playermessage;

        player->powers[pw_mapcoords]--;

        // [crispy] discard instead of going static
        if (!player->powers[pw_mapcoords])
        {
            player->message = "";
        }
    }

    // let movement keys cancel each other out
    if (strafe) 
    { 
        if (!cmd->angleturn)
        {
#ifdef __LIBRETRO__
            if (turnright)
#else
            if (gamekeydown[key_right] || mousebuttons[mousebturnright])
#endif
            {
                // fprintf(stderr, "strafe right\n");
                side += sidemove[speed];
            }
#ifdef __LIBRETRO__
            if (turnleft)
#else
            if (gamekeydown[key_left] || mousebuttons[mousebturnleft])
#endif
            {
                //	fprintf(stderr, "strafe left\n");
                side -= sidemove[speed];
            }
            if (use_analog && joyxmove)
            {
                joyxmove = joyxmove * joystick_move_sensitivity / 10;
                joyxmove = BETWEEN(-FRACUNIT, FRACUNIT, joyxmove);
                side += FixedMul(sidemove[speed], joyxmove);
            }
            else if (joystick_move_sensitivity)
            {
                if (joyxmove > 0)
                    side += sidemove[speed];
                if (joyxmove < 0)
                    side -= sidemove[speed];
            }
        }
    } 
    else 
    { 
#ifdef __LIBRETRO__
	if (turnright)
	    angle -= ArrowTurn(tspeed, speed);
	if (turnleft)
	    angle += ArrowTurn(tspeed, speed);
#else
	if (gamekeydown[key_right] || mousebuttons[mousebturnright])
	    angle -= angleturn[tspeed];
	if (gamekeydown[key_left] || mousebuttons[mousebturnleft])
	    angle += angleturn[tspeed];
#endif
        if (use_analog && joyxmove)
        {
            // Cubic response curve allows for finer control when stick
            // deflection is small.
            joyxmove = FixedMul(FixedMul(joyxmove, joyxmove), joyxmove);
            joyxmove = joyxmove * joystick_turn_sensitivity / 10;
            angle -= FixedMul(angleturn[1], joyxmove);
        }
        else if (joystick_turn_sensitivity)
        {
            if (joyxmove > 0)
                angle -= angleturn[tspeed];
            if (joyxmove < 0)
                angle += angleturn[tspeed];
        }
    } 
 
    if (gamekeydown[key_up] || gamekeydown[key_alt_up]) // [crispy] add key_alt_*
    {
	// fprintf(stderr, "up\n");
	forward += forwardmove[speed]; 
    }
    if (gamekeydown[key_down] || gamekeydown[key_alt_down]) // [crispy] add key_alt_*
    {
	// fprintf(stderr, "down\n");
	forward -= forwardmove[speed]; 
    }

    if (use_analog && joyymove)
    {
        joyymove = joyymove * joystick_move_sensitivity / 10;
        joyymove = BETWEEN(-FRACUNIT, FRACUNIT, joyymove);
        forward -= FixedMul(forwardmove[speed], joyymove);
    }
    else if (joystick_move_sensitivity)
    {
        if (joyymove < 0)
            forward += forwardmove[speed];
        if (joyymove > 0)
            forward -= forwardmove[speed];
    }

    if (gamekeydown[key_strafeleft] || gamekeydown[key_alt_strafeleft] // [crispy] add key_alt_*
     || joybuttons[joybstrafeleft]
     || mousebuttons[mousebstrafeleft])
    {
        side -= sidemove[speed];
    }

    if (gamekeydown[key_straferight] || gamekeydown[key_alt_straferight] // [crispy] add key_alt_*
     || joybuttons[joybstraferight]
     || mousebuttons[mousebstraferight])
    {
        side += sidemove[speed]; 
    }

    if (use_analog && joystrafemove)
    {
        joystrafemove = joystrafemove * joystick_move_sensitivity / 10;
        joystrafemove = BETWEEN(-FRACUNIT, FRACUNIT, joystrafemove);
        side += FixedMul(sidemove[speed], joystrafemove);
    }
    else if (joystick_move_sensitivity)
    {
        if (joystrafemove < 0)
            side -= sidemove[speed];
        if (joystrafemove > 0)
            side += sidemove[speed];
    }

    // [crispy] look up/down/center keys
    if (crispy->freelook)
    {
        static unsigned int kbdlookctrl = 0;

        if (gamekeydown[key_lookup])
        {
            look = lspeed;
            kbdlookctrl += ticdup;
        }
        else
        if (gamekeydown[key_lookdown])
        {
            look = -lspeed;
            kbdlookctrl += ticdup;
        }
        else
        if (joylook && joystick_look_sensitivity)
        {
            if (use_analog)
            {
                joylook = joylook * joystick_look_sensitivity / 10;
                joylook = BETWEEN(-FRACUNIT, FRACUNIT, joylook);
                look = -FixedMul(2, joylook);
            }
            else
            {
                if (joylook < 0)
                {
                    look = lspeed;
                }

                if (joylook > 0)
                {
                    look = -lspeed;
                }
            }
            kbdlookctrl += ticdup;
        }
        else
        // [crispy] keyboard lookspring
        if (gamekeydown[key_lookcenter] || (crispy->freelook == FREELOOK_SPRING && kbdlookctrl))
        {
            look = TOCENTER;
            kbdlookctrl = 0;
        }
    }

    // [crispy] jump keys
    if (critical->jump)
    {
        if (gamekeydown[key_jump] || mousebuttons[mousebjump]
            || joybuttons[joybjump])
        {
            cmd->arti |= AFLAG_JUMP;
        }
    }

    // buttons
    cmd->chatchar = HU_dequeueChatChar(); 
 
#ifdef __LIBRETRO__
    // [AYCDoom] (not while they toggle the automap's follow mode)
    if (!AutomapTakesButtons())
#endif
    if (gamekeydown[key_fire] || mousebuttons[mousebfire] 
	|| joybuttons[joybfire]) 
	cmd->buttons |= BT_ATTACK; 
 
    if (gamekeydown[key_use]
     || joybuttons[joybuse]
     || mousebuttons[mousebuse])
    { 
	cmd->buttons |= BT_USE;
	// clear double clicks if hit use button 
	dclicks = 0;                   
    } 

    // If the previous or next weapon button is pressed, the
    // next_weapon variable is set to change weapons when
    // we generate a ticcmd.  Choose a new weapon.

    if (gamestate == GS_LEVEL && next_weapon != 0)
    {
        i = G_NextWeapon(next_weapon);
        cmd->buttons |= BT_CHANGE;
        cmd->buttons |= i << BT_WEAPONSHIFT;
    }
    else
    {
        // Check weapon keys.

        for (i=0; i<arrlen(weapon_keys); ++i)
        {
            int key = *weapon_keys[i];

            if (gamekeydown[key])
            {
                cmd->buttons |= BT_CHANGE;
                cmd->buttons |= i<<BT_WEAPONSHIFT;
                break;
            }
        }
    }

    next_weapon = 0;

    // mouse
    if (mousebuttons[mousebforward]) 
    {
	forward += forwardmove[speed];
    }
    if (mousebuttons[mousebbackward])
    {
        forward -= forwardmove[speed];
    }

    if (dclick_use)
    {
        // forward double click
        if (mousebuttons[mousebforward] != dclickstate && dclicktime > 1 ) 
        { 
            dclickstate = mousebuttons[mousebforward]; 
            if (dclickstate) 
                dclicks++; 
            if (dclicks == 2) 
            { 
                cmd->buttons |= BT_USE; 
                dclicks = 0; 
            } 
            else 
                dclicktime = 0; 
        } 
        else 
        { 
            dclicktime += ticdup; 
            if (dclicktime > 20) 
            { 
                dclicks = 0; 
                dclickstate = 0; 
            } 
        }
        
        // strafe double click
        bstrafe =
            mousebuttons[mousebstrafe] 
            || joybuttons[joybstrafe]; 
        if (bstrafe != dclickstate2 && dclicktime2 > 1 ) 
        { 
            dclickstate2 = bstrafe; 
            if (dclickstate2) 
                dclicks2++; 
            if (dclicks2 == 2) 
            { 
                cmd->buttons |= BT_USE; 
                dclicks2 = 0; 
            } 
            else 
                dclicktime2 = 0; 
        } 
        else 
        { 
            dclicktime2 += ticdup; 
            if (dclicktime2 > 20) 
            { 
                dclicks2 = 0; 
                dclickstate2 = 0; 
            } 
        } 
    }

    // [crispy] mouse look
    if ((crispy->freelook && mousebuttons[mousebmouselook]) ||
         crispy->mouselook)
    {
        const double vert = CalcMouseVert(mousey);
        cmd->lookdir += mouse_y_invert ? CarryPitch(-vert) : CarryPitch(vert);
    }
    else
    if (!novert)
    {
    forward += CarryMouseVert(CalcMouseVert(mousey));
    }

    // [crispy] single click on mouse look button centers view
    if (crispy->freelook)
    {
        static unsigned int mbmlookctrl = 0;

        // [crispy] single click view centering
        if (mousebuttons[mousebmouselook]) // [crispy] clicked
        {
            mbmlookctrl += ticdup;
        }
        else
        // [crispy] released
        if (mbmlookctrl)
        {
            if (crispy->freelook == FREELOOK_SPRING || mbmlookctrl < SLOWTURNTICS) // [crispy] short click
            {
                look = TOCENTER;
            }
            mbmlookctrl = 0;
        }
    }

    if (strafe && !cmd->angleturn)
	side += CarryMouseSide(CalcMouseSide(mousex));

    mousex_angleturn = cmd->angleturn;

    if (mousex_angleturn == 0)
    {
        // No movement in the previous frame

        testcontrols_mousespeed = 0;
    }
    
    if (angle)
    {
        cmd->angleturn = CarryAngle(cmd->angleturn + angle);
        localview.ticangleturn = crispy->fliplevels ?
            (mousex_angleturn - cmd->angleturn) :
            (cmd->angleturn - mousex_angleturn);
    }

    mousex = mousey = 0;

#ifdef __LIBRETRO__
    // [AYCDoom] Always Run on SR50, in a tic that does not turn
    side = SR50Side(side, speed, cmd->angleturn != 0);
#endif
	 
    if (forward > MAXPLMOVE) 
	forward = MAXPLMOVE; 
    else if (forward < -MAXPLMOVE) 
	forward = -MAXPLMOVE; 
    if (side > MAXPLMOVE) 
	side = MAXPLMOVE; 
    else if (side < -MAXPLMOVE) 
	side = -MAXPLMOVE; 
 
    cmd->forwardmove += forward; 
    cmd->sidemove += side;

    // [crispy]
    localview.angle = 0;
    localview.rawangle = 0.0;
    prevcarry = carry;

    // [crispy] lookdir delta is stored in the lower 4 bits of the lookfly variable
    if (player->playerstate == PST_LIVE)
    {
        if (look < 0)
        {
            look += 16;
        }
        cmd->lookfly = look;
    }
    
    // special buttons
    // [crispy] suppress pause when a new game is started
    if (sendpause && gameaction != ga_newgame) 
    { 
	sendpause = false; 
	// [crispy] ignore un-pausing in menus during demo recording
	if (!(menuactive && demorecording && paused) && gameaction != ga_loadgame)
	{
	cmd->buttons = BT_SPECIAL | BTS_PAUSE; 
	}
    } 
 
    if (sendsave) 
    { 
	sendsave = false; 
	cmd->buttons = BT_SPECIAL | BTS_SAVEGAME | (savegameslot<<BTS_SAVESHIFT); 
    } 

    if (crispy->fliplevels)
    {
	mousex_angleturn = -mousex_angleturn;
	cmd->angleturn = -cmd->angleturn;
	cmd->sidemove = -cmd->sidemove;
    }

    // low-res turning

    if (LOWRES_TURN)
    {
        signed short desired_angleturn;

        desired_angleturn = cmd->angleturn;

        // round angleturn to the nearest 256 unit boundary
        // for recording demos with single byte values for turn

        cmd->angleturn = (desired_angleturn + 128) & 0xff00;

        if (angle)
        {
            localview.ticangleturn = cmd->angleturn - mousex_angleturn;
        }

        // Carry forward the error from the reduced resolution to the
        // next tic, so that successive small movements can accumulate.

        prevcarry.angle += crispy->fliplevels ?
                            cmd->angleturn - desired_angleturn :
                            desired_angleturn - cmd->angleturn;
    }
} 
 

#ifdef __LIBRETRO__
//
// [AYCDoom] G_BuildLocalTiccmd
// The ticcmd of a local player after player 1, from the gamepad of its
// port: what G_BuildTiccmd() does with player 1's gamepad (analog moving,
// turning and looking, running, weapon cycling, jumping...).
//
void G_BuildLocalTiccmd (ticcmd_t *cmd, int maketic, int playernum)
{
    static boolean autorun[MAXLOCALPLAYERS];
    static boolean autorun_set[MAXLOCALPLAYERS];
    static unsigned int lookctrl[MAXLOCALPLAYERS];
    static int turnheld_local[MAXLOCALPLAYERS];
    static char playermessage[MAXLOCALPLAYERS][48];
    player_t *const player = &players[playernum];
    localpad_t *const pad = &localpads[playernum];
    const unsigned int pressed = pad->pressed;
    boolean turnleft = (pad->held & LP_TURNLEFT) != 0;
    boolean turnright = (pad->held & LP_TURNRIGHT) != 0;
    boolean strafe;
    int speed;
    int tspeed;
    int angle = 0;
    int forward = 0;
    int side = 0;
    int look = 0;
    int quickstep;
    fixed_t value;

    memset(cmd, 0, sizeof(*cmd));
    pad->pressed = 0;

    // Not playing (single player, demos): an empty ticcmd.
    if (playernum >= localplayers || !playeringame[playernum])
    {
        autorun_set[playernum] = false;
        return;
    }

    cmd->consistancy = consistancy[playernum][maketic % BACKUPTICS];

    // Always run: the setting of the game, then the player's own.
    if (!autorun_set[playernum])
    {
        autorun[playernum] = key_speed >= NUMKEYS || joybspeed >= MAX_JOY_BUTTONS;
        autorun_set[playernum] = true;
    }

    if (pressed & LP_AUTORUN)
    {
        autorun[playernum] = !autorun[playernum];
        M_snprintf(playermessage[playernum], sizeof(playermessage[playernum]),
                   "ALWAYS RUN %s%s", crstr[CR_GREEN],
                   autorun[playernum] ? "ON" : "OFF");
        player->message = playermessage[playernum];
        S_StartSoundOptional(NULL, sfx_mnusli, sfx_swtchn);
    }

    if ((pressed & LP_AUTOMAP) && gamestate == GS_LEVEL && !menuactive)
    {
        D_SplitToggleAutomap(playernum);
    }

    strafe = (pad->held & LP_STRAFE) != 0;
    speed = autorun[playernum] ^ ((pad->held & LP_RUN) != 0);

    // The player's automap: the fire button toggles its follow mode, and
    // not following the player, the left stick and the D-pad pan it
    // instead of moving the player.
    if (D_SplitAutomapOpen(playernum))
    {
        if (pressed & LP_FIRE)
        {
            AM_SplitToggleFollow(playernum);
        }

        if (!AM_SplitFollowing(playernum))
        {
            AM_SplitPan(playernum,
                        pad->strafe + (turnright ? FRACUNIT : 0)
                                    - (turnleft ? FRACUNIT : 0),
                        -pad->move, (pad->held & LP_RUN) != 0);
            pad->strafe = pad->move = 0;
            turnleft = turnright = false;
        }
    }

    // A quick turn under way: no other D-pad or stick turning.
    quickstep = QuickTurnStep(playernum);

    if (quickstep)
    {
        angle += quickstep;
        turnleft = turnright = false;
        pad->turn = 0;
    }

    // The D-pad turns as player 1's turn keys do: slowly at first.
    if (turnleft || turnright || pad->turn)
    {
        turnheld_local[playernum] += ticdup;
    }
    else
    {
        turnheld_local[playernum] = 0;
    }

    tspeed = (turnheld_local[playernum] < SLOWTURNTICS) ? 2 : speed;

    // Turning (or strafing with the strafe button held).
    value = pad->turn;

    if (strafe)
    {
        if (turnright)
        {
            side += sidemove[speed];
        }

        if (turnleft)
        {
            side -= sidemove[speed];
        }

        if (value)
        {
            value = value * joystick_move_sensitivity / 10;
            value = BETWEEN(-FRACUNIT, FRACUNIT, value);
            side += FixedMul(sidemove[speed], value);
        }
    }
    else
    {
        if (turnright)
        {
            angle -= ArrowTurn(tspeed, speed);
        }

        if (turnleft)
        {
            angle += ArrowTurn(tspeed, speed);
        }

        if (value)
        {
            // Cubic response curve, as for player 1.
            value = FixedMul(FixedMul(value, value), value);
            value = value * joystick_turn_sensitivity / 10;
            angle -= FixedMul(angleturn[1], value);
        }
    }

    // Moving and strafing.
    value = pad->move;

    if (value)
    {
        value = value * joystick_move_sensitivity / 10;
        value = BETWEEN(-FRACUNIT, FRACUNIT, value);
        forward -= FixedMul(forwardmove[speed], value);
    }

    value = pad->strafe;

    if (value)
    {
        value = value * joystick_move_sensitivity / 10;
        value = BETWEEN(-FRACUNIT, FRACUNIT, value);
        side += FixedMul(sidemove[speed], value);
    }

    // Looking up and down, centering the view.
    if (crispy->freelook)
    {
        value = pad->look;

        if (value && joystick_look_sensitivity)
        {
            value = value * joystick_look_sensitivity / 10;
            value = BETWEEN(-FRACUNIT, FRACUNIT, value);
            look = -FixedMul(2, value);
            lookctrl[playernum] += ticdup;
        }
        else if (crispy->freelook == FREELOOK_SPRING && lookctrl[playernum])
        {
            look = TOCENTER;
            lookctrl[playernum] = 0;
        }
    }

    if (critical->jump && (pad->held & LP_JUMP))
    {
        cmd->arti |= AFLAG_JUMP;
    }

    if ((pad->held & LP_FIRE) && !D_SplitAutomapOpen(playernum))
    {
        cmd->buttons |= BT_ATTACK;
    }

    if (pad->held & LP_USE)
    {
        cmd->buttons |= BT_USE;
    }

    // Weapon cycling; with the player's automap open, the same buttons
    // zoom it out and in while held (faster with the run button).
    if (D_SplitAutomapOpen(playernum))
    {
        AM_SplitZoom(playernum, (pad->held & LP_NEXTWEAPON) ? 1
                              : (pad->held & LP_PREVWEAPON) ? -1 : 0,
                     (pad->held & LP_RUN) != 0);
    }
    else if (gamestate == GS_LEVEL && player->mo != NULL
          && (pressed & (LP_PREVWEAPON | LP_NEXTWEAPON)))
    {
        const int direction = (pressed & LP_NEXTWEAPON) ? 1 : -1;

        cmd->buttons |= BT_CHANGE;
        cmd->buttons |= G_NextWeaponFor(player, direction) << BT_WEAPONSHIFT;
    }

    // Always Run on SR50, in a tic that does not turn.
    side = SR50Side(side, speed, angle != 0);

    forward = BETWEEN(-MAXPLMOVE, MAXPLMOVE, forward);
    side = BETWEEN(-MAXPLMOVE, MAXPLMOVE, side);

    cmd->forwardmove += forward;
    cmd->sidemove += side;
    cmd->angleturn = angle;

    // The lookdir delta is stored in the lower 4 bits of lookfly.
    if (player->playerstate == PST_LIVE)
    {
        if (look < 0)
        {
            look += 16;
        }
        cmd->lookfly = look;
    }

    if (crispy->fliplevels)
    {
        cmd->angleturn = -cmd->angleturn;
        cmd->sidemove = -cmd->sidemove;
    }

    if (LOWRES_TURN)
    {
        cmd->angleturn = (cmd->angleturn + 128) & 0xff00;
    }
}

//
// [AYCDoom] G_SetLocalPlayers
// The players of a new game: one, or a local multiplayer game with the
// given game mode (the deathmatch value).
//
static void G_PrintLocalPlayers (void)
{
    static const char *const modes[] = {
        "co-operative", "deathmatch", "deathmatch 2.0", "deathmatch 3.0"
    };

    if (LOCALGAME)
    {
        printf("Local game: %d players, %s\n", localplayers,
               modes[BETWEEN(0, 3, deathmatch)]);
    }
}

void G_SetLocalPlayers (int numplayers, int gamemode)
{
    int i;

    localplayers = BETWEEN(1, MAXLOCALPLAYERS, numplayers);
    netgame = LOCALGAME;
    deathmatch = netgame ? BETWEEN(0, 3, gamemode) : 0;

    for (i = 0; i < MAXPLAYERS; i++)
    {
        playeringame[i] = i < localplayers;
    }

    consoleplayer = displayplayer = 0;

    G_PrintLocalPlayers();
}

// [AYCDoom] the players of a loaded game: those of the savegame
static void G_SetLocalPlayersFromSave (void)
{
    int numplayers = 1;

    while (numplayers < MAXLOCALPLAYERS && playeringame[numplayers])
    {
        numplayers++;
    }

    localplayers = numplayers;
    netgame = LOCALGAME;

    if (!netgame)
    {
        deathmatch = 0;
    }

    consoleplayer = displayplayer = 0;

    G_PrintLocalPlayers();
}
#endif

//
// G_DoLoadLevel 
//
void G_DoLoadLevel (void) 
{ 
    int             i; 

#ifdef __LIBRETRO__
    ClearQuickTurns(); // [AYCDoom]
#endif

    // [crispy] NRFTL / The Master Levels
    if (crispy->havenerve || crispy->havemaster)
    {
        if (crispy->havemaster && gameepisode == 3)
        {
            gamemission = pack_master;
        }
        else
        if (crispy->havenerve && gameepisode == 2)
        {
            gamemission = pack_nerve;
        }
        else
        {
            gamemission = doom2;
        }
    }
    else
    {
        if (gamemission == pack_master)
        {
            gameepisode = 3;
        }
        else
        if (gamemission == pack_nerve)
        {
            gameepisode = 2;
        }
    }

    // Set the sky map.
    // First thing, we have a dummy sky texture name,
    //  a flat. The data is in the WAD only because
    //  we look for an actual index, instead of simply
    //  setting one.

    skyflatnum = R_FlatNumForName(DEH_String(SKYFLATNAME));

    // The "Sky never changes in Doom II" bug was fixed in
    // the id Anthology version of doom2.exe for Final Doom.
    // [crispy] correct "Sky never changes in Doom II" bug
    if ((gamemode == commercial)
     && (gameversion == exe_final2 || gameversion == exe_chex || true))
    {
        const char *skytexturename;

        // nerve skies
        if (gamemap < 12 && (gameepisode == 2 || gamemission == pack_nerve))
        {
            if (gamemap >= 4 && gamemap <= 8)
                skytexturename = "SKY3";
            else
                skytexturename = "SKY1";
        }
        // masterlevel skies
        else if (gamemap < 21 && (gameepisode == 3 || gamemission == pack_master))
        {
            if (D_CheckMasterlevelKex())
            {
                // masterlevels kex skies
                if (gamemap == 10)
                    skytexturename = "SKY3";
                else
                if (gamemap <= 9)
                    skytexturename = "SKYM1";
                else
                if (gamemap >= 16)
                    skytexturename = "SKYM3";
                else
                    skytexturename = "SKYM2";
            }
            else
            {
                // masterlevels psn/unity skies
                if (gamemap < 12 || gamemap == 14 || gamemap == 15)
                    skytexturename = "SKY1";
                else
                if (gamemap >= 19)
                    skytexturename = "SKY3";
                else
                    skytexturename = "SKY2";
            }
        }
        // doom2 skies
        else
        {
            if (gamemap < 12)
                skytexturename = "SKY1";
            else
            if (gamemap < 21)
                skytexturename = "SKY2";
            else
                skytexturename = "SKY3";
        }

        skytexturename = DEH_String(skytexturename);

        skytexture = R_TextureNumForName(skytexturename);
    }
    // [crispy] sky texture scales
    R_InitSkyMap();

    levelstarttic = gametic;        // for time calculation
    
    if (wipegamestate == GS_LEVEL) 
	wipegamestate = -1;             // force a wipe 

    gamestate = GS_LEVEL; 

    for (i=0 ; i<MAXPLAYERS ; i++) 
    { 
	turbodetected[i] = false;
	if (playeringame[i] && players[i].playerstate == PST_DEAD) 
	    players[i].playerstate = PST_REBORN; 
	memset (players[i].frags,0,sizeof(players[i].frags)); 
    } 
		 
    // [crispy] update the "singleplayer" variable
#ifdef __LIBRETRO__
    // [AYCDoom] a local multiplayer game has no network to keep in sync
    CheckCrispySingleplayer(!demorecording && !demoplayback && (!netgame || LOCALGAME));
#else
    CheckCrispySingleplayer(!demorecording && !demoplayback && !netgame);
#endif

    // [crispy] double ammo
    if (crispy->moreammo && !crispy->singleplayer)
    {
        const char message[] = "The -doubleammo option is not supported"
                               " for demos and\n"
                               " network play.";
        if (!demo_p) demorecording = false;
        I_Error(message);
    }

    // [crispy] pistol start
    if (crispy->pistolstart)
    {
        if (crispy->singleplayer)
        {
#ifdef __LIBRETRO__
            for (i = 0; i < localplayers; i++)
            {
                G_PlayerReborn(i);
            }
#else
            G_PlayerReborn(0);
#endif
        }
        else if ((demoplayback || netdemo) && !singledemo)
        {
            // no-op - silently ignore pistolstart when playing demo from the
            // demo reel
        }
        else
        {
            const char message[] = "The -pistolstart option is not supported"
                                   " for demos and\n"
                                   " network play.";
            if (!demo_p) demorecording = false;
            I_Error(message);
        }
    }

    P_SetupLevel (gameepisode, gamemap, 0, gameskill);    
    displayplayer = consoleplayer;		// view the guy you are playing    
    gameaction = ga_nothing; 
    Z_CheckHeap ();
    
    // clear cmd building stuff

    memset (gamekeydown, 0, sizeof(gamekeydown));
    joyxmove = joyymove = joystrafemove = joylook = 0;
    mousex = mousey = 0;
    memset(&localview, 0, sizeof(localview)); // [crispy]
    memset(&carry, 0, sizeof(carry)); // [crispy]
    memset(&prevcarry, 0, sizeof(prevcarry)); // [crispy]
    memset(&basecmd, 0, sizeof(basecmd)); // [crispy]
    sendpause = sendsave = paused = false;
    memset(mousearray, 0, sizeof(mousearray));
    memset(joyarray, 0, sizeof(joyarray));
    R_SetGoobers(false);

    // [crispy] jff 4/26/98 wake up the status bar in case were coming out of a DM demo
    // [crispy] killough 5/13/98: in case netdemo has consoleplayer other than green
    ST_Start();
    HU_Start();
#ifdef __LIBRETRO__
    D_SplitStart();
#endif

    if (testcontrols)
    {
        players[consoleplayer].message = "Press escape to quit.";
    }
} 

static void SetJoyButtons(unsigned int buttons_mask)
{
    int i;

    for (i=0; i<MAX_JOY_BUTTONS; ++i)
    {
        int button_on = (buttons_mask & (1 << i)) != 0;

        // Detect button press:

        if (!joybuttons[i] && button_on)
        {
            // Weapon cycling:

#ifdef __LIBRETRO__
            // [AYCDoom] quick turn taps
            if (i == joybturnleft || i == joybturnright)
            {
                G_TurnTap(consoleplayer, i == joybturnleft ? 1 : -1,
                          gamekeydown[key_strafe] || mousebuttons[mousebstrafe]
                          || (joybstrafe >= 0
                              && (buttons_mask & (1u << joybstrafe)) != 0));
            }

            if (AutomapTakesButtons())
            {
            }
            else
#endif
            if (i == joybprevweapon)
            {
                next_weapon = -1;
            }
            else if (i == joybnextweapon)
            {
                next_weapon = 1;
            }
        }

        joybuttons[i] = button_on;
    }
}

static void SetMouseButtons(unsigned int buttons_mask)
{
    int i;

    for (i=0; i<MAX_MOUSE_BUTTONS; ++i)
    {
        unsigned int button_on = (buttons_mask & (1 << i)) != 0;

        // Detect button press:

        if (!mousebuttons[i] && button_on)
        {
#ifdef __LIBRETRO__
            if (AutomapTakesButtons())
            {
            }
            else
#endif
            if (i == mousebprevweapon)
            {
                next_weapon = -1;
            }
            else if (i == mousebnextweapon)
            {
                next_weapon = 1;
            }
        }

	mousebuttons[i] = button_on;
    }
}

//
// G_Responder  
// Get info needed to make ticcmd_ts for the players.
// 
boolean G_Responder (event_t* ev) 
{ 
    // [crispy] demo pause (from prboom-plus)
    if (gameaction == ga_nothing && 
        (demoplayback || gamestate == GS_DEMOSCREEN))
    {
        if (ev->type == ev_keydown && ev->data1 == key_pause)
        {
            if (paused ^= 2)
                S_PauseSound();
            else
                S_ResumeSound();
            return true;
        }
    }

    // [crispy] demo fast-forward
    if (ev->type == ev_keydown && ev->data1 == key_demospeed && 
        (demoplayback || gamestate == GS_DEMOSCREEN))
    {
        singletics = !singletics;
        return true;
    }
 
    // allow spy mode changes even during the demo
#ifdef __LIBRETRO__
    // [AYCDoom] not in a local multiplayer game: every player has a view
    if (gamestate == GS_LEVEL && ev->type == ev_keydown && !LOCALGAME
     && ev->data1 == key_spy && (singledemo || !deathmatch) )
#else
    if (gamestate == GS_LEVEL && ev->type == ev_keydown 
     && ev->data1 == key_spy && (singledemo || !deathmatch) )
#endif
    {
	// spy mode 
	do 
	{ 
	    displayplayer++; 
	    if (displayplayer == MAXPLAYERS) 
		displayplayer = 0; 
	} while (!playeringame[displayplayer] && displayplayer != consoleplayer); 
	// [crispy] killough 3/7/98: switch status bar views too
	ST_Start();
	HU_Start();
	S_UpdateSounds(players[displayplayer].mo);
	// [crispy] re-init automap variables for correct player arrow angle
	if (automapactive)
	AM_initVariables();
	return true; 
    }
    
    // any other key pops up menu if in demos
    if (gameaction == ga_nothing && !singledemo && 
	(demoplayback || gamestate == GS_DEMOSCREEN) 
	) 
    { 
	if (ev->type == ev_keydown ||  
	    (ev->type == ev_mouse && ev->data1) || 
	    (ev->type == ev_joystick && ev->data1) ) 
	{ 
	    // [crispy] play a sound if the menu is activated with a different key than ESC
	    if (!menuactive && crispy->soundfix)
		S_StartSoundOptional(NULL, sfx_mnuopn, sfx_swtchn); // [NS] Optional menu sounds.
	    M_StartControlPanel (); 
	    joywait = I_GetTime() + 5;
	    return true; 
	} 
	return false; 
    } 

    if (gamestate == GS_LEVEL) 
    { 
#if 0 
	if (devparm && ev->type == ev_keydown && ev->data1 == ';') 
	{ 
	    G_DeathMatchSpawnPlayer (0); 
	    return true; 
	} 
#endif 
	if (HU_Responder (ev)) 
	    return true;	// chat ate the event 
	if (ST_Responder (ev)) 
	    return true;	// status window ate it 
	if (AM_Responder (ev)) 
	    return true;	// automap ate it 
    } 
	 
    if (gamestate == GS_FINALE) 
    { 
	if (F_Responder (ev)) 
	    return true;	// finale ate the event 
    } 

    if (testcontrols && ev->type == ev_mouse)
    {
        // If we are invoked by setup to test the controls, save the 
        // mouse speed so that we can display it on-screen.
        // Perform a low pass filter on this so that the thermometer 
        // appears to move smoothly.

        testcontrols_mousespeed = abs(ev->data2);
    }

    // If the next/previous weapon keys are pressed, set the next_weapon
    // variable to change weapons when the next ticcmd is generated.

    if (ev->type == ev_keydown && ev->data1 == key_prevweapon)
    {
        next_weapon = -1;
    }
    else if (ev->type == ev_keydown && ev->data1 == key_nextweapon)
    {
        next_weapon = 1;
    }

    switch (ev->type) 
    { 
      case ev_keydown: 
	if (ev->data1 == key_pause) 
	{ 
	    sendpause = true; 
	}
        else if (ev->data1 <NUMKEYS) 
        {
#ifdef __LIBRETRO__
	    // [AYCDoom] quick turn taps
	    if (!gamekeydown[ev->data1]
	     && (ev->data1 == key_left || ev->data1 == key_right))
	    {
		G_TurnTap(consoleplayer, ev->data1 == key_left ? 1 : -1,
		          gamekeydown[key_strafe] || mousebuttons[mousebstrafe]
		          || joybuttons[joybstrafe]);
	    }
#endif
	    gamekeydown[ev->data1] = true; 
        }

	return true;    // eat key down events 
 
      case ev_keyup: 
	if (ev->data1 <NUMKEYS) 
	    gamekeydown[ev->data1] = false; 
	return false;   // always let key up events filter down 
		 
      case ev_mouse: 
        SetMouseButtons(ev->data1);
        mousex += ev->data2;
        mousey += ev->data3;
	return true;    // eat events 
 
      case ev_joystick: 
#ifdef __LIBRETRO__
        // [AYCDoom] the turning stick pushed sideways twice: a quick turn
        // (it strafes with Strafe On held)
        {
            static int stickside;
            const unsigned int b = (unsigned int) ev->data1;

            G_StickTurnTap(consoleplayer, &stickside, ev->data2,
                           gamekeydown[key_strafe]
                           || mousebuttons[mousebstrafe]
                           || (joybstrafe >= 0 && (b & (1u << joybstrafe))));
        }
#endif
        SetJoyButtons(ev->data1);
	joyxmove = ev->data2; 
	joyymove = ev->data3; 
        joystrafemove = ev->data4;
        joylook = ev->data5;
	return true;    // eat events 
 
      default: 
	break; 
    } 
 
    return false; 
} 
 
// [crispy] For fast polling.
void G_FastResponder (void)
{
    if (newfastmouse)
    {
        mousex += fastmouse.data2;
        mousey += fastmouse.data3;

        newfastmouse = false;
    }
}
 
// [crispy]
void G_PrepTiccmd (void)
{
    const boolean strafe = gamekeydown[key_strafe] ||
        mousebuttons[mousebstrafe] || joybuttons[joybstrafe];

    if (mousex && !strafe)
    {
        localview.rawangle -= CalcMouseAngle(mousex);
        basecmd.angleturn = CarryAngle(localview.rawangle);
        localview.angle = crispy->fliplevels ?
            -(basecmd.angleturn << 16) : (basecmd.angleturn << 16);
        mousex = 0;
    }

    if (mousey && crispy->mouselook)
    {
        const double vert = CalcMouseVert(mousey);
        basecmd.lookdir += mouse_y_invert ?
                            CarryPitch(-vert): CarryPitch(vert);
        mousey = 0;
    }
}

// [crispy] re-read game parameters from command line
#ifdef __LIBRETRO__
// [AYCDoom] the parameters of the command line, or the ones Setup chose
// since (G_SetGameParms): a level restarted while a demo records keeps
// those of the demo's header
static boolean parms_from_setup;
static boolean setup_respawnparm, setup_fastparm, setup_nomonsters;

void G_SetGameParms (boolean respawn, boolean fast, boolean nomonst)
{
    parms_from_setup = true;
    respawnparm = setup_respawnparm = respawn;
    fastparm = setup_fastparm = fast;
    nomonsters = setup_nomonsters = nomonst;
}
#endif

static void G_ReadGameParms (void)
{
#ifdef __LIBRETRO__
    if (parms_from_setup)
    {
        respawnparm = setup_respawnparm;
        fastparm = setup_fastparm;
        nomonsters = setup_nomonsters;
        return;
    }
#endif
    respawnparm = M_CheckParm ("-respawn");
    fastparm = M_CheckParm ("-fast");
    nomonsters = M_CheckParm ("-nomonsters");
}
 
// [crispy] take a screenshot after rendering the next frame
static void G_CrispyScreenShot()
{
    // [crispy] increase screenshot filename limit
    V_ScreenShot("DOOM%04i.%s");
    if (gamestate == GS_LEVEL)
        players[consoleplayer].message = DEH_String("screen shot");
    if (crispy->screenshot == 2)
    {
        R_SetViewSize(BETWEEN(3, 11, screenblocks), detailLevel);
    }
    crispy->screenshot = 0;
}

//
// G_Ticker
// Make ticcmd_ts for the players.
//
#ifdef __LIBRETRO__
// [AYCDoom] Something the original could not play back is in the demo
// being recorded (what: a string constant): a toast, once per demo.
void G_NotVanillaInDemo (const char *what)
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
    fprintf(stderr, "Demo %s: %s\n", demoname, msg);
    LR_ShowMessage(msg, 360);
}

// [AYCDoom] A demo records as vanilla DOOM would record it, whatever the
// core options say (G_LibretroRecordDemo): should anything come back on
// that vanilla DOOM would not play back the same, it goes off again, or a
// toast says so.
static void G_CheckVanillaRecording (void)
{
    int i, numplayers = 0;

    for (i = 0; i < MAXPLAYERS; i++)
    {
        if (playeringame[i])
        {
            numplayers++;
        }
    }

    if (numplayers > VANILLA_MAXPLAYERS)
    {
        G_NotVanillaInDemo("more than four players are in the demo");
    }

    // Vertical aiming, jumping, walking over and under monsters,
    // projectile self-damage (crispy->singleplayer: the "critical"
    // settings act)
    if (crispy->singleplayer)
    {
        CheckCrispySingleplayer(false);
        G_NotVanillaInDemo("Vanilla-Breaking options came on (off again)");
    }

    if (levelTimer)
    {
        levelTimer = false;
        G_NotVanillaInDemo("a level time limit came on (off again)");
    }

    if (fraglimit)
    {
        fraglimit = 0;
        G_NotVanillaInDemo("a frag limit came on (off again)");
    }

    if (longtics)
    {
        G_NotVanillaInDemo("the Doom 1.91 demo format (longtics)");
    }
    else if (!lowres_turn)
    {
        lowres_turn = true;
        G_NotVanillaInDemo("shorttic turning went off (on again)");
    }
}

boolean G_LibretroDemoEnded (void)
{
    return demo_to_setup;
}

void G_LibretroClearDemoEnd (void)
{
    demo_to_setup = false;
}

// [AYCDoom] A new or loaded game ends the playback of a demo (the menu
// allows both): the demo file's memory goes, and the end of the game no
// longer brings setup back.
static void G_LeaveDemoPlayback (void)
{
    if (!demoplayback)
    {
        return;
    }

    if (demo_file_buffer != NULL)
    {
        Z_Free(demo_file_buffer);
        demo_file_buffer = NULL;
    }

    demo_is_file = false;
    singledemo = false;
}
#endif

void G_Ticker (void) 
{ 
    int		i;
    int		buf; 
    ticcmd_t*	cmd;

#ifdef __LIBRETRO__
    // [AYCDoom] the demo of Setup's "Record a demo" or "Replay a demo" is
    // over: nothing more happens until the core is back in setup
    if (demo_to_setup)
    {
        return;
    }

    if (demorecording)
    {
        G_CheckVanillaRecording();
    }
#endif
    
    // do player reborns if needed
    for (i=0 ; i<MAXPLAYERS ; i++) 
	if (playeringame[i] && players[i].playerstate == PST_REBORN) 
	    G_DoReborn (i);
#ifdef __LIBRETRO__
	// [AYCDoom] and players waiting for room to spawn, in the same turn
	else if (playeringame[i] && gamestate == GS_LEVEL && !paused
	      && P_PlayerWaiting (&players[i]))
	    G_WaitingPlayerSpawns (i);
#endif
    
    // do things to change the game state
    while (gameaction != ga_nothing) 
    { 
	switch (gameaction) 
	{ 
	  case ga_loadlevel: 
	    G_DoLoadLevel (); 
	    break; 
	  case ga_newgame: 
	    // [crispy] re-read game parameters from command line
	    G_ReadGameParms();
	    G_DoNewGame (); 
	    break; 
	  case ga_loadgame: 
	    // [crispy] re-read game parameters from command line
	    G_ReadGameParms();
	    G_DoLoadGame (); 
	    break; 
	  case ga_savegame: 
	    G_DoSaveGame (); 
	    break; 
	  case ga_playdemo: 
	    G_DoPlayDemo (); 
	    break; 
	  case ga_completed: 
	    G_DoCompleted (); 
	    break; 
	  case ga_victory: 
	    F_StartFinale (); 
	    break; 
	  case ga_worlddone: 
	    G_DoWorldDone (); 
	    break; 
	  case ga_screenshot: 
	    // [crispy] redraw view without weapons and HUD
        if (gamestate == GS_LEVEL)
        {
            if (crispy->screenshot == 2 && (!automapactive || crispy->automapoverlay))
            {
                R_SetViewSize(11, detailLevel);
                R_ExecuteSetViewSize();
            }
        }
        // [crispy] screenshot always after drawing is done
        crispy->post_rendering_hook = G_CrispyScreenShot;
	    gameaction = ga_nothing; 
	    break; 
	  case ga_nothing: 
	    break; 
	} 
    }

#ifdef __LIBRETRO__
    // [AYCDoom] Failsafe: whichever way the demo started, the
    // Vanilla-Breaking settings ("critical") never act while it plays
    // (while it records, G_CheckVanillaRecording sees to it).
    if (demoplayback && crispy->singleplayer)
    {
        CheckCrispySingleplayer(false);
    }
#endif
    
    // [crispy] demo sync of revenant tracers and RNG (from prboom-plus)
#ifdef __LIBRETRO__
    // [AYCDoom] the menu pauses a local multiplayer game too
    if (paused & 2 || (!demoplayback && menuactive && (!netgame || LOCALGAME)))
#else
    if (paused & 2 || (!demoplayback && menuactive && !netgame))
#endif
    {
        demostarttic++;
    }
    else
    {     
    // get commands, check consistancy,
    // and build new consistancy check
    buf = (gametic/ticdup)%BACKUPTICS; 
 
    for (i=0 ; i<MAXPLAYERS ; i++)
    {
	if (playeringame[i]) 
	{ 
	    cmd = &players[i].cmd; 

	    memcpy(cmd, &netcmds[i], sizeof(ticcmd_t));

	    if (demoplayback) 
		G_ReadDemoTiccmd (cmd); 
	    // [crispy] do not record tics while still playing back in demo continue mode
	    if (demorecording && !demoplayback)
		G_WriteDemoTiccmd (cmd);
	    
	    // check for turbo cheats

            // check ~ 4 seconds whether to display the turbo message. 
            // store if the turbo threshold was exceeded in any tics
            // over the past 4 seconds.  offset the checking period
            // for each player so messages are not displayed at the
            // same time.

            if (cmd->forwardmove > TURBOTHRESHOLD)
            {
                turbodetected[i] = true;
            }

            if ((gametic & 31) == 0 
             && ((gametic >> 5) % MAXPLAYERS) == i
             && turbodetected[i])
            {
                static char turbomessage[80];
                M_snprintf(turbomessage, sizeof(turbomessage),
                           "%s is turbo!", player_names[i]);
                players[consoleplayer].message = turbomessage;
                turbodetected[i] = false;
            }

	    if (netgame && !netdemo && !(gametic%ticdup) ) 
	    { 
		if (gametic > BACKUPTICS 
#ifdef __LIBRETRO__
		    && !LOCALGAME
#endif
		    && consistancy[i][buf] != cmd->consistancy) 
		{ 
		    I_Error ("consistency failure (%i should be %i)",
			     cmd->consistancy, consistancy[i][buf]); 
		} 
		if (players[i].mo) 
		    consistancy[i][buf] = players[i].mo->x; 
		else 
		    consistancy[i][buf] = rndindex; 
	    } 
	}
    }
    
    // [crispy] increase demo tics counter
    if (demoplayback || demorecording)
    {
	    defdemotics++;
    }

    // check for special buttons
    for (i=0 ; i<MAXPLAYERS ; i++)
    {
	if (playeringame[i]) 
	{ 
	    if (players[i].cmd.buttons & BT_SPECIAL) 
	    { 
		switch (players[i].cmd.buttons & BT_SPECIALMASK) 
		{ 
		  case BTS_PAUSE: 
		    paused ^= 1; 
		    if (paused) 
			S_PauseSound (); 
		    else 
		    // [crispy] Fixed bug when music was hearable with zero volume
		    if (musicVolume)
			S_ResumeSound (); 
		    break; 
					 
		  case BTS_SAVEGAME: 
		    // [crispy] never override savegames by demo playback
		    if (demoplayback)
			break;
		    if (!savedescription[0]) 
                    {
                        M_StringCopy(savedescription, "NET GAME",
                                     sizeof(savedescription));
                    }

		    savegameslot =  
			(players[i].cmd.buttons & BTS_SAVEMASK)>>BTS_SAVESHIFT; 
		    gameaction = ga_savegame; 
		    // [crispy] un-pause immediately after saving
		    // (impossible to send save and pause specials within the same tic)
		    if (demorecording && paused)
			sendpause = true;
		    break; 
		} 
	    } 
	}
    }
    }

    // Have we just finished displaying an intermission screen?

    if (oldgamestate == GS_INTERMISSION && gamestate != GS_INTERMISSION)
    {
        WI_End();
    }

    oldgamestate = gamestate;
    oldleveltime = leveltime;

    // [crispy] no pause at intermission screen during demo playback 
    // to avoid desyncs (from prboom-plus)
#ifdef __LIBRETRO__
    if ((paused & 2 || (!demoplayback && menuactive && (!netgame || LOCALGAME)))
        && gamestate != GS_LEVEL)
#else
    if ((paused & 2 || (!demoplayback && menuactive && !netgame)) 
        && gamestate != GS_LEVEL)
#endif
    {
    return;
    }
    
    // do main actions
    switch (gamestate) 
    { 
      case GS_LEVEL: 
	P_Ticker (); 
	ST_Ticker (); 
	AM_Ticker (); 
#ifdef __LIBRETRO__
	D_SplitTicker (); // [AYCDoom] the messages of the local players
#endif
	HU_Ticker ();            
	break; 
	 
      case GS_INTERMISSION: 
	WI_Ticker (); 
	break; 
			 
      case GS_FINALE: 
	F_Ticker (); 
	break; 
 
      case GS_DEMOSCREEN: 
	D_PageTicker (); 
	break;
    }        
} 
 
 
//
// PLAYER STRUCTURE FUNCTIONS
// also see P_SpawnPlayer in P_Things
//

//
// G_InitPlayer 
// Called at the start.
// Called by the game initialization functions.
//
void G_InitPlayer (int player) 
{
    // clear everything else to defaults
    G_PlayerReborn (player); 
}
 
 

//
// G_PlayerFinishLevel
// Can when a player completes a level.
//
void G_PlayerFinishLevel (int player) 
{ 
    player_t*	p; 
	 
    p = &players[player]; 
	 
    memset (p->powers, 0, sizeof (p->powers)); 
    memset (p->cards, 0, sizeof (p->cards)); 
    memset (p->tryopen, 0, sizeof (p->tryopen)); // [crispy] blinking key or skull in the status bar
    p->mo->flags &= ~MF_SHADOW;		// cancel invisibility 
    p->extralight = 0;			// cancel gun flashes 
    p->fixedcolormap = 0;		// cancel ir gogles 
    p->damagecount = 0;			// no palette changes 
    p->bonuscount = 0; 
    // [crispy] reset additional player properties
    p->lookdir = p->oldlookdir =
    p->centering =
    p->jumpTics =
    p->recoilpitch = p->oldrecoilpitch =
    p->btuse = p->btuse_tics = 0;
} 
 

//
// G_PlayerReborn
// Called after a player dies 
// almost everything is cleared and initialized 
//
#ifdef __LIBRETRO__
// [AYCDoom] Core options Multiplayer > Spawn With Shotgun, Keep Keys on
// Death, Keep Weapons on Death: local games alone, never in a demo (one
// that plays has a single local player).
boolean spawn_with_shotgun, keep_keys_on_death, keep_weapons_on_death;

#define MP_OPTIONS (LOCALGAME && !demorecording && !demoplayback)

// The co-op player respawning (G_DoReborn), who keeps what those say.
static int reborn_keeper = -1;

boolean P_GiveAmmo (player_t *player, ammotype_t ammo, int num,
                    boolean dropped);
#endif

void G_PlayerReborn (int player) 
{ 
    player_t*	p; 
    int		i; 
    int		frags[MAXPLAYERS]; 
    int		killcount;
    int		itemcount;
    int		secretcount; 
#ifdef __LIBRETRO__
    const boolean keeper = player == reborn_keeper && MP_OPTIONS
                        && !deathmatch;
    boolean cards[NUMCARDS];
    boolean weapons[NUMWEAPONS];

    reborn_keeper = -1;
    memcpy(cards, players[player].cards, sizeof(cards));
    memcpy(weapons, players[player].weaponowned, sizeof(weapons));
#endif
	 
    memcpy (frags,players[player].frags,sizeof(frags)); 
    killcount = players[player].killcount; 
    itemcount = players[player].itemcount; 
    secretcount = players[player].secretcount; 
	 
    p = &players[player]; 
    memset (p, 0, sizeof(*p)); 
 
    memcpy (players[player].frags, frags, sizeof(players[player].frags)); 
    players[player].killcount = killcount; 
    players[player].itemcount = itemcount; 
    players[player].secretcount = secretcount; 
 
    p->usedown = p->attackdown = true;	// don't do anything immediately 
    p->playerstate = PST_LIVE;       
    p->health = deh_initial_health;     // Use dehacked value
    // [crispy] negative player health
    p->neghealth = p->health;
    p->readyweapon = p->pendingweapon = wp_pistol; 
    p->weaponowned[wp_fist] = true; 
    p->weaponowned[wp_pistol] = true; 
    p->ammo[am_clip] = deh_initial_bullets; 
	 
    for (i=0 ; i<NUMAMMO ; i++) 
	p->maxammo[i] = maxammo[i]; 

#ifdef __LIBRETRO__
    // [AYCDoom] Keep Keys/Weapons on Death: a co-op player keeps their keys
    // and weapons (not their ammo), the pistol in hand
    if (keeper && keep_keys_on_death)
    {
	memcpy(p->cards, cards, sizeof(cards));
    }

    if (keeper && keep_weapons_on_death)
    {
	memcpy(p->weaponowned, weapons, sizeof(weapons));
    }

    // [AYCDoom] Spawn With Shotgun: in deathmatch, the shotgun in hand,
    // with the shells of one picked up (more in altdeath, double at the
    // skills that double ammo)
    if (spawn_with_shotgun && deathmatch && MP_OPTIONS)
    {
	p->weaponowned[wp_shotgun] = true;
	p->readyweapon = p->pendingweapon = wp_shotgun;
	P_GiveAmmo(p, am_shell, deathmatch == 2 ? 2 : 5, false);
    }
#endif
}

//
// G_CheckSpot  
// Returns false if the player cannot be respawned
// at the given mapthing_t spot  
// because something is occupying it 
//
void P_SpawnPlayer (mapthing_t* mthing); 
 
boolean
G_CheckSpot
( int		playernum,
  mapthing_t*	mthing ) 
{ 
    fixed_t		x;
    fixed_t		y; 
    subsector_t*	ss; 
    mobj_t*		mo; 
    int			i;
	
    if (!players[playernum].mo)
    {
	// first spawn of level, before corpses
	for (i=0 ; i<playernum ; i++)
	    if (players[i].mo->x == mthing->x << FRACBITS
		&& players[i].mo->y == mthing->y << FRACBITS)
		return false;	
	return true;
    }
		
    x = mthing->x << FRACBITS; 
    y = mthing->y << FRACBITS; 
	 
    if (!P_CheckPosition (players[playernum].mo, x, y) ) 
	return false; 
 
    // flush an old corpse if needed 
    if (bodyqueslot >= BODYQUESIZE) 
	P_RemoveMobj (bodyque[bodyqueslot%BODYQUESIZE]); 
    bodyque[bodyqueslot%BODYQUESIZE] = players[playernum].mo; 
    bodyqueslot++; 

    // spawn a teleport fog
    ss = R_PointInSubsector (x,y);


    // The code in the released source looks like this:
    //
    //    an = ( ANG45 * (((unsigned int) mthing->angle)/45) )
    //         >> ANGLETOFINESHIFT;
    //    mo = P_SpawnMobj (x+20*finecosine[an], y+20*finesine[an]
    //                     , ss->sector->floorheight
    //                     , MT_TFOG);
    //
    // But 'an' can be a signed value in the DOS version. This means that
    // we get a negative index and the lookups into finecosine/finesine
    // end up dereferencing values in finetangent[].
    // A player spawning on a deathmatch start facing directly west spawns
    // "silently" with no spawn fog. Emulate this.
    //
    // This code is imported from PrBoom+.

    {
        fixed_t xa, ya;

        // This calculation overflows in Vanilla Doom, so use unsigned arithmetic
        // for a defined wraparound. 'an' is then always within [0, 8191].
        const uint32_t k = (uint32_t)((signed int) mthing->angle / 45);
        const int an = (int)(((uint32_t)ANG45 * k) >> ANGLETOFINESHIFT);

        switch (an)
        {
            case 4096:  // -4096:
                xa = finetangent[2048];    // finecosine[-4096]
                ya = finetangent[0];       // finesine[-4096]
                break;
            case 5120:  // -3072:
                xa = finetangent[3072];    // finecosine[-3072]
                ya = finetangent[1024];    // finesine[-3072]
                break;
            case 6144:  // -2048:
                xa = finesine[0];          // finecosine[-2048]
                ya = finetangent[2048];    // finesine[-2048]
                break;
            case 7168:  // -1024:
                xa = finesine[1024];       // finecosine[-1024]
                ya = finetangent[3072];    // finesine[-1024]
                break;
            case 0:
            case 1024:
            case 2048:
            case 3072:
                xa = finecosine[an];
                ya = finesine[an];
                break;
            default:
                I_Error("G_CheckSpot: unexpected angle %d\n", an);
                xa = ya = 0;
                break;
        }

        // Vanilla Doom wraps around here (20 * finetangent[0] overflows).
        mo = P_SpawnMobj((fixed_t)(x + 20 * (int64_t)xa),
                         (fixed_t)(y + 20 * (int64_t)ya),
                             ss->sector->floorheight, MT_TFOG);
    }

    if (players[consoleplayer].viewz != 1) 
	S_StartSound (mo, sfx_telept);	// don't start sound on first frame 
 
    return true; 
} 


#ifdef __LIBRETRO__
// [AYCDoom] The spots of a local deathmatch game: its deathmatch starts,
// and the player starts too on a map with fewer than four (vanilla needs
// four).
static int G_DeathMatchSpots (mapthing_t *spots)
{
    const int selections = deathmatch_p - deathmatchstarts;
    int numspots = 0;
    int i;

    for (i = 0; i < selections; i++)
    {
        spots[numspots++] = deathmatchstarts[i];
    }

    for (i = 0; i < MAXPLAYERS && selections < 4; i++)
    {
        if (playerstartsingame[i])
        {
            spots[numspots++] = playerstarts[i];
        }
    }

    if (numspots == 0)
    {
        I_Error ("No deathmatch or player starts on this map");
    }

    return numspots;
}

// Where a co-op player respawns, the first spot with room in turn: its
// start, the other players' starts (as vanilla), then (local games) next
// to another player and the deathmatch starts. 'check' tells if there is
// room at a spot: G_CheckSpot, or P_RoomForWaitingPlayer for a waiting
// player, who looks next to the other players less often (it takes
// time).
static boolean G_CoopSpot (int playernum,
                           boolean (*check) (int, mapthing_t *),
                           boolean nextto, mapthing_t *spot)
{
    int i;

    *spot = playerstarts[playernum];
    spot->type = playernum + 1;

    if (check (playernum, spot))
    {
        return true;
    }

    for (i = 0; i < MAXPLAYERS; i++)
    {
        // only the starts of this map's players (vanilla's four in other
        // games)
        if (LOCALGAME ? i >= localplayers : i >= VANILLA_MAXPLAYERS)
        {
            break;
        }

        *spot = playerstarts[i];
        spot->type = playernum + 1; // fake as other player

        if (check (playernum, spot))
        {
            return true;
        }
    }

    if (!LOCALGAME || demorecording)
    {
        return false;
    }

    if (nextto && P_FindSpotNextToPlayers (playernum, spot)
     && check (playernum, spot))
    {
        return true;
    }

    for (i = 0; i < deathmatch_p - deathmatchstarts; i++)
    {
        *spot = deathmatchstarts[i];
        spot->type = playernum + 1;

        if (check (playernum, spot))
        {
            return true;
        }
    }

    return false;
}

// A waiting player (see P_PlayerWaiting) spawns at a spot with room, if
// there is one now. Called each tic, the lower numbers first (G_Ticker).
static void G_WaitingPlayerSpawns (int playernum)
{
    mapthing_t spot;

    if (deathmatch)
    {
        mapthing_t spots[MAX_DM_STARTS + MAXPLAYERS];
        const int numspots = G_DeathMatchSpots (spots);
        int j;

        // in turn from the start of its turn (see G_DeathMatchSpawnPlayer)
        for (j = 0; j < numspots; j++)
        {
            spot = spots[(playernum + j) % numspots];
            spot.type = playernum + 1;

            if (P_RoomForWaitingPlayer (playernum, &spot))
            {
                P_EndWaiting (playernum, &spot);
                return;
            }
        }
    }
    else if (G_CoopSpot (playernum, P_RoomForWaitingPlayer,
                         (leveltime & 7) == 0, &spot))
    {
        P_EndWaiting (playernum, &spot);
    }
}
#endif

//
// G_DeathMatchSpawnPlayer 
// Spawns a player at one of the random death match spots 
// called at level load and each death 
//
void G_DeathMatchSpawnPlayer (int playernum) 
{ 
    int             i,j; 
    int				selections; 
	 
    selections = deathmatch_p - deathmatchstarts; 
#ifdef __LIBRETRO__
    // [AYCDoom] local games: maps with fewer than four deathmatch starts
    // too (see G_DeathMatchSpots), and a player without a free start in 20
    // tries takes the first free one in turn from the start of its turn
    // (the players take turns over the starts: with four starts, player 5
    // has start 1), else waits there for room (see G_WaitingPlayerSpawns)
    // (while a demo records, only where vanilla DOOM stops with an error;
    // so the demo of one plays back)
    if ((LOCALGAME && (!demorecording || selections < 4))
     || (netdemo && selections < 4))
    {
        mapthing_t spots[MAX_DM_STARTS + MAXPLAYERS];
        const int numspots = G_DeathMatchSpots (spots);

        if (demorecording)
        {
            G_NotVanillaInDemo("fewer than four deathmatch starts "
                               "(vanilla DOOM stops with an error)");
        }

        for (j = 0; j < 20; j++)
        {
            i = P_Random() % numspots;
            if (G_CheckSpot (playernum, &spots[i]))
            {
                break;
            }
        }

        if (j == 20)
        {
            for (j = 0; j < numspots; j++)
            {
                i = (playernum + j) % numspots;
                if (G_CheckSpot (playernum, &spots[i]))
                {
                    break;
                }
            }

            if (j == numspots)
            {
                i = playernum % numspots;
                spots[i].type = playernum + 1;
                P_SpawnWaitingPlayer (&spots[i]);
                return;
            }
        }

        spots[i].type = playernum + 1;
        P_SpawnPlayer (&spots[i]);
        return;
    }
#endif
    if (selections < 4) 
	I_Error ("Only %i deathmatch spots, 4 required", selections); 
 
    for (j=0 ; j<20 ; j++) 
    { 
	i = P_Random() % selections; 
	if (G_CheckSpot (playernum, &deathmatchstarts[i]) ) 
	{ 
	    deathmatchstarts[i].type = playernum+1; 
	    P_SpawnPlayer (&deathmatchstarts[i]); 
	    return; 
	} 
    } 
 
    // no good spot, so the player will probably get stuck 
#ifdef __LIBRETRO__
    // [AYCDoom] players 5 to 8 of a network game have no start of their
    // own: a free deathmatch start, else a place next to another player,
    // else the last spot tried
    if (!playerstartsingame[playernum])
    {
	mapthing_t spot;

	for (j = 0; j < selections; j++)
	{
	    if (G_CheckSpot (playernum, &deathmatchstarts[j]))
	    {
		deathmatchstarts[j].type = playernum+1;
		P_SpawnPlayer (&deathmatchstarts[j]);
		return;
	    }
	}

	if (P_FindSpotNextToPlayers (playernum, &spot))
	{
	    P_SpawnPlayer (&spot);
	    return;
	}

	deathmatchstarts[i].type = playernum+1;
	P_SpawnPlayer (&deathmatchstarts[i]);
	return;
    }
#endif
    P_SpawnPlayer (&playerstarts[playernum]); 
} 

// [crispy] clear the "savename" variable,
// i.e. restart level from scratch upon resurrection
static inline void G_ClearSavename ()
{
    M_StringCopy(savename, "", sizeof(savename));
}

//
// G_DoReborn 
// 
void G_DoReborn (int playernum) 
{ 
#ifndef __LIBRETRO__
    int                             i; 
#endif
	 
    if (!netgame)
    {
	// [crispy] if the player dies and the game has been loaded or saved
	// in the mean time, reload that savegame instead of restarting the level
	// when "Run" is pressed upon resurrection
	if (crispy->singleplayer && *savename && speedkeydown())
	gameaction = ga_loadgame;
	else
	{
	// reload the level from scratch
	gameaction = ga_loadlevel;  
	G_ClearSavename();
	}
    }
    else 
    {
	// respawn at the start

	// first dissasociate the corpse 
	players[playernum].mo->player = NULL;   
		 
	// spawn at random spot if in death match 
	if (deathmatch) 
	{ 
	    G_DeathMatchSpawnPlayer (playernum); 
	    return; 
	} 
		 
#ifdef __LIBRETRO__
	// [AYCDoom] Keep Keys/Weapons on Death (G_PlayerReborn, which each
	// spawn below calls)
	reborn_keeper = playernum;

	// [AYCDoom] the starts, then (local games) next to another player or
	// a deathmatch start, else waiting at its start for room (see
	// G_WaitingPlayerSpawns)
	{
	    mapthing_t spot;

	    if (G_CoopSpot (playernum, G_CheckSpot, true, &spot))
	    {
		P_SpawnPlayer (&spot);
		return;
	    }

	    spot = playerstarts[playernum];
	    spot.type = playernum + 1;

	    if (LOCALGAME && !demorecording)
	    {
		P_SpawnWaitingPlayer (&spot);
		return;
	    }

	    // he's going to be inside something.  Too bad.
	    P_SpawnPlayer (&spot);
	}
#else
	if (G_CheckSpot (playernum, &playerstarts[playernum]) ) 
	{ 
	    P_SpawnPlayer (&playerstarts[playernum]); 
	    return; 
	}
	
	// try to spawn at one of the other players spots 
	for (i=0 ; i<MAXPLAYERS ; i++)
	{
	    if (G_CheckSpot (playernum, &playerstarts[i]) ) 
	    { 
		playerstarts[i].type = playernum+1;	// fake as other player 
		P_SpawnPlayer (&playerstarts[i]); 
		playerstarts[i].type = i+1;		// restore 
		return; 
	    }	    
	    // he's going to be inside something.  Too bad.
	}
	P_SpawnPlayer (&playerstarts[playernum]); 
#endif
    } 
} 
 
 
void G_ScreenShot (void) 
{ 
    gameaction = ga_screenshot; 
} 
 


// DOOM Par Times
static const int pars[7][10] =
{ 
    {0}, 
    {0,30,75,120,90,165,180,180,30,165}, 
    {0,90,90,90,120,90,360,240,30,170}, 
    {0,90,45,90,150,90,90,165,30,135} 
    // [crispy] Episode 4 par times from the BFG Edition
   ,{0,165,255,135,150,180,390,135,360,180}
    // [crispy] Episode 5 par times from Sigil v1.21
   ,{0,90,150,360,420,780,420,780,300,660}
    // [crispy] Episode 6 par times from Sigil II v1.0
   ,{0,480,300,240,420,510,840,960,390,450}
}; 

// DOOM II Par Times
static const int cpars[32] =
{
    30,90,120,120,90,150,120,120,270,90,	//  1-10
    210,150,150,150,210,150,420,150,210,150,	// 11-20
    240,150,180,150,150,300,330,420,300,180,	// 21-30
    120,30					// 31-32
};

// Chex Quest Par Times
static const int chexpars[6] =
{ 
    0,120,360,480,200,360
}; 
 
// [crispy] No Rest For The Living par times from the BFG Edition
static const int npars[9] =
{
    75,105,120,105,210,105,165,105,135
};

//
// G_DoCompleted 
//
boolean		secretexit; 
 
void G_ExitLevel (void) 
{ 
    secretexit = false; 
    G_ClearSavename();
    gameaction = ga_completed; 
} 

// Here's for the german edition.
void G_SecretExitLevel (void) 
{ 
    // IF NO WOLF3D LEVELS, NO SECRET EXIT!
    if ( (gamemode == commercial)
      && (W_CheckNumForName("map31")<0))
	secretexit = false;
    else
	secretexit = true; 
    G_ClearSavename();
    gameaction = ga_completed; 
} 

// [crispy] format time for level statistics
#define TIMESTRSIZE 16
static void G_FormatLevelStatTime(char *str, int tics)
{
    int exitHours, exitMinutes;
    float exitTime, exitSeconds;

    exitTime = (float) tics / 35;
    exitHours = exitTime / 3600;
    exitTime -= exitHours * 3600;
    exitMinutes = exitTime / 60;
    exitTime -= exitMinutes * 60;
    exitSeconds = exitTime;

    if (exitHours)
    {
        M_snprintf(str, TIMESTRSIZE, "%d:%02d:%05.2f",
                    exitHours, exitMinutes, exitSeconds);
    }
    else
    {
        M_snprintf(str, TIMESTRSIZE, "%01d:%05.2f", exitMinutes, exitSeconds);
    }
}

// [crispy] Write level statistics upon exit
static void G_WriteLevelStat(void)
{
    FILE *fstream;

    int i, playerKills = 0, playerItems = 0, playerSecrets = 0;

    char levelString[8];
    char levelTimeString[TIMESTRSIZE];
    char totalTimeString[TIMESTRSIZE];
    char *decimal;

    static boolean firsttime = true;

    if (firsttime)
    {
        firsttime = false;
        fstream = M_fopen("levelstat.txt", "w");
    }
    else
    {
        fstream = M_fopen("levelstat.txt", "a");
    }

    if (fstream == NULL)
    {
        fprintf(stderr, "G_WriteLevelStat: Unable to open levelstat.txt for writing!\n");
        return;
    }
    
    if (gamemode == commercial)
    {
        M_snprintf(levelString, sizeof(levelString), "MAP%02d", gamemap);
    }
    else
    {
        M_snprintf(levelString, sizeof(levelString), "E%dM%d",
                    gameepisode, gamemap);
    }

    G_FormatLevelStatTime(levelTimeString, leveltime);
    G_FormatLevelStatTime(totalTimeString, totalleveltimes + leveltime);

    // Total time ignores centiseconds
    decimal = strchr(totalTimeString, '.');
    if (decimal != NULL)
    {
        *decimal = '\0';
    }

    for (i = 0; i < MAXPLAYERS; i++)
    {
        if (playeringame[i])
        {
            playerKills += players[i].killcount;
            playerItems += players[i].itemcount;
            playerSecrets += players[i].secretcount;
        }
    }

    fprintf(fstream, "%s%s - %s (%s)  K: %d/%d  I: %d/%d  S: %d/%d\n",
            levelString, (secretexit ? "s" : ""),
            levelTimeString, totalTimeString, playerKills, totalkills, 
            playerItems, totalitems, playerSecrets, totalsecret);

    fclose(fstream);
}
 
void G_DoCompleted (void) 
{ 
    int             i; 

    // [crispy] Write level statistics upon exit
    if (M_ParmExists("-levelstat"))
    {
        G_WriteLevelStat();
    }
	 
    gameaction = ga_nothing; 
 
    for (i=0 ; i<MAXPLAYERS ; i++) 
	if (playeringame[i]) 
	    G_PlayerFinishLevel (i);        // take away cards and stuff 
	 
    if (automapactive) 
	AM_Stop (); 
	
    if (gamemode != commercial)
    {
        // Chex Quest ends after 5 levels, rather than 8.

        if (gameversion == exe_chex)
        {
            // [crispy] display tally screen after Chex Quest E1M5
            /*
            if (gamemap == 5)
            {
                gameaction = ga_victory;
                return;
            }
            */
        }
        else
        {
            switch(gamemap)
            {
            // [crispy] display tally screen after ExM8
            /*
              case 8:
                gameaction = ga_victory;
                return;
            */
              case 9: 
                for (i=0 ; i<MAXPLAYERS ; i++) 
                    players[i].didsecret = true; 
                break;
            }
        }
    }

// [crispy] disable redundant code
/*
//#if 0  Hmmm - why?
    if ( (gamemap == 8)
	 && (gamemode != commercial) ) 
    {
	// victory 
	gameaction = ga_victory; 
	return; 
    } 
	 
    if ( (gamemap == 9)
	 && (gamemode != commercial) ) 
    {
	// exit secret level 
	for (i=0 ; i<MAXPLAYERS ; i++) 
	    players[i].didsecret = true; 
    } 
//#endif
*/
    
	 
    wminfo.didsecret = players[consoleplayer].didsecret; 
    wminfo.epsd = gameepisode -1; 
    wminfo.last = gamemap -1;
    
    // wminfo.next is 0 biased, unlike gamemap
    if ( gamemission == pack_nerve && gamemap <= 9 )
    {
	if (secretexit)
	    switch(gamemap)
	    {
	      case  4: wminfo.next = 8; break;
	    }
	else
	    switch(gamemap)
	    {
	      case  9: wminfo.next = 4; break;
	      default: wminfo.next = gamemap;
	    }
    }
    else
    if ( gamemission == pack_master && gamemap <= 21 )
    {
        wminfo.next = gamemap;
        // [crispy] kex masterlevel secret detour?
        if (D_CheckMasterlevelKex())
        {
            // [crispy] bad dream secret exit in TEETH
            if (gamemap == 18 && secretexit)
                wminfo.next = 20;
            // [crispy] bloodsea keep after bad dream secret
            else if (gamemap == 21)
                wminfo.next = 18;
        }
    }
    else
    if ( gamemode == commercial)
    {
	if (secretexit)
	    if (gamemap == 2 && critical->havemap33)
	      wminfo.next = 32;
	    else
	    switch(gamemap)
	    {
	      case 15: wminfo.next = 30; break;
	      case 31: wminfo.next = 31; break;
	    }
	else
	    if (gamemap == 33 && critical->havemap33)
	      wminfo.next = 2;
	    else
	    switch(gamemap)
	    {
	      case 31:
	      case 32: wminfo.next = 15; break;
	      default: wminfo.next = gamemap;
	    }
    }
    else
    {
	if (secretexit) 
	{
	    if (critical->havee1m10 && gameepisode == 1 && gamemap == 1)
	    wminfo.next = 9; // [crispy] go to secret level E1M10 "Sewers"
	    else
	    wminfo.next = 8; 	// go to secret level 
	}
	else if (gamemap == 9) 
	{
	    // returning from secret level 
	    switch (gameepisode) 
	    { 
	      case 1: 
	      case 6:
		wminfo.next = 3; 
		break; 
	      case 2: 
		wminfo.next = 5; 
		break; 
	      case 3: 
	      case 5: // [crispy] Sigil
		wminfo.next = 6; 
		break; 
	      case 4:
		wminfo.next = 2;
		break;
	    }                
	} 
	else
	if (critical->havee1m10 && gameepisode == 1 && gamemap == 10)
	    wminfo.next = 1; // [crispy] returning from secret level E1M10 "Sewers"
	else 
	    wminfo.next = gamemap;          // go to next level 
    }
		 
    wminfo.maxkills = totalkills; 
    wminfo.maxitems = totalitems; 
    wminfo.maxsecret = totalsecret; 
    wminfo.maxfrags = 0; 

    // Set par time. Exceptions are added for purposes of
    // statcheck regression testing.
    if (gamemode == commercial)
    {
        // map33 reads its par time from beyond the cpars[] array
        if (gamemap == 33)
        {
            int cpars32;

            memcpy(&cpars32, DEH_String(GAMMALVL0), sizeof(int));
            cpars32 = LONG(cpars32);

            wminfo.partime = TICRATE*cpars32;
        }
        // [crispy] support [PARS] sections in BEX files
        else if (bex_cpars[gamemap-1])
        {
            wminfo.partime = TICRATE*bex_cpars[gamemap-1];
        }
        // [crispy] par times for NRFTL
        else if (gamemission == pack_nerve)
        {
            wminfo.partime = TICRATE*npars[gamemap-1];
        }
        else
        {
            wminfo.partime = TICRATE*cpars[gamemap-1];
        }
    }
    // Doom episode 4 doesn't have a par time, so this
    // overflows into the cpars array.
    else if (gameepisode < 4 ||
        // [crispy] single player par times for episode 4
        (gameepisode == 4 && crispy->singleplayer) ||
        // [crispy] par times for Sigil
        gameepisode == 5 ||
        // [crispy] par times for Sigil II
        gameepisode == 6)
    {
        // [crispy] support [PARS] sections in BEX files
        if (bex_pars[gameepisode][gamemap])
        {
            wminfo.partime = TICRATE*bex_pars[gameepisode][gamemap];
        }
        else
        if (gameversion == exe_chex && gameepisode == 1 && gamemap < 6)
        {
            wminfo.partime = TICRATE*chexpars[gamemap];
        }
        else
        {
            wminfo.partime = TICRATE*pars[gameepisode][gamemap];
        }
    }
    else
    {
        wminfo.partime = TICRATE*cpars[gamemap];
    }

    wminfo.pnum = consoleplayer; 
 
    for (i=0 ; i<MAXPLAYERS ; i++) 
    { 
	wminfo.plyr[i].in = playeringame[i]; 
	wminfo.plyr[i].skills = players[i].killcount; 
	wminfo.plyr[i].sitems = players[i].itemcount; 
	wminfo.plyr[i].ssecret = players[i].secretcount; 
	wminfo.plyr[i].stime = leveltime; 
	memcpy (wminfo.plyr[i].frags, players[i].frags 
		, sizeof(wminfo.plyr[i].frags)); 
    } 
 
    // [crispy] CPhipps - total time for all completed levels
    // cph - modified so that only whole seconds are added to the totalleveltimes
    // value; so our total is compatible with the "naive" total of just adding
    // the times in seconds shown for each level. Also means our total time
    // will agree with Compet-n.
    wminfo.totaltimes = (totalleveltimes += (leveltime - leveltime % TICRATE));

    gamestate = GS_INTERMISSION; 
    viewactive = false; 
    automapactive = false; 

    // [crispy] no statdump output for ExM8
    if (gamemode == commercial || gamemap != 8)
    {
    StatCopy(&wminfo);
    }
 
    WI_Start (&wminfo); 
} 


//
// G_WorldDone 
//
void G_WorldDone (void) 
{ 
    gameaction = ga_worlddone; 

    if (secretexit) 
      // [crispy] special-casing for E1M10 "Sewers" support
      // i.e. avoid drawing the splat for E1M9 already
      if (!crispy->havee1m10 || gameepisode != 1 || gamemap != 1)
	players[consoleplayer].didsecret = true; 

    if ( gamemission == pack_nerve )
    {
	switch (gamemap)
	{
	  case 8:
	    F_StartFinale ();
	    break;
	}
    }
    else
    if ( gamemission == pack_master )
    {
    if (D_CheckMasterlevelKex())
    {
        if (gamemap == 20)
        F_StartFinale ();
    }
    else
    {
	switch (gamemap)
	{
	  case 20:
	    if (secretexit)
		break;
	  case 21:
	    F_StartFinale ();
	    break;
	}      
    }
    }
    else
    if ( gamemode == commercial )
    {
	switch (gamemap)
	{
	  case 15:
	  case 31:
	    if (!secretexit)
		break;
	  case 6:
	  case 11:
	  case 20:
	  case 30:
	    F_StartFinale ();
	    break;
	}
    }
    // [crispy] display tally screen after ExM8
    else
    if ( gamemap == 8 || (gameversion == exe_chex && gamemap == 5) )
    {
	gameaction = ga_victory;
    }
} 
 
void G_DoWorldDone (void) 
{        
    gamestate = GS_LEVEL; 
    gamemap = wminfo.next+1; 
    G_DoLoadLevel (); 
    gameaction = ga_nothing; 
    viewactive = true; 
} 
 


//
// G_InitFromSavegame
// Can be called by the startup code or the menu task. 
//


void G_LoadGame (char* name) 
{ 
    M_StringCopy(savename, name, sizeof(savename));
    gameaction = ga_loadgame; 
} 

int savedleveltime = 0; // [crispy] moved here for level time logging
void G_DoLoadGame (void) 
{ 
#ifdef __LIBRETRO__
    if (startloadgame < 0)
    {
        G_LeaveDemoPlayback();
    }
#endif
	 
    // [crispy] loaded game must always be single player.
    // Needed for ability to use a further game loading, as well as
    // cheat codes and other single player only specifics.
    if (startloadgame == -1)
    {
	netdemo = false;
	netgame = false;
	deathmatch = false;
    }
    gameaction = ga_nothing; 
	 
    save_stream = M_fopen(savename, "rb");

    if (save_stream == NULL)
    {
        I_Error("Could not load savegame %s", savename);
    }

    // [crispy] read extended savegame data,
    //          first pass: read "savewadfilename"
    P_ReadExtendedSaveGameData(0);

    // [crispy] check if WAD file is valid to restore saved map
    if (savewadfilename)
    {
        // [crispy] strings are not equal
        if (!savemaplumpinfo ||
            // [crispy] case-insensitive, so "doom.wad" matches "DOOM.WAD"
            strcasecmp(savewadfilename, W_WadNameForLump(savemaplumpinfo)))
        {
            M_ForceLoadGame();
            fclose(save_stream);
            return;
        }
        else
        // [crispy] strings are equal, but not identical
        if (savewadfilename != W_WadNameForLump(savemaplumpinfo))
        {
            free(savewadfilename);
        }
    }
    savewadfilename = NULL;

    savegame_error = false;

    if (!P_ReadSaveGameHeader())
    {
        // [crispy] indicate game version mismatch
        extern void M_LoadGameVerMismatch ();
        M_LoadGameVerMismatch();
        fclose(save_stream);
        return;
    }

    savedleveltime = leveltime;

#ifdef __LIBRETRO__
    // [AYCDoom] a local multiplayer game goes on with its players
    G_SetLocalPlayersFromSave();
#endif
    
    // load a base level 
    G_InitNew (gameskill, gameepisode, gamemap); 
 
    leveltime = savedleveltime;
    savedleveltime = 0;

    // dearchive all the modifications
    P_UnArchivePlayers (); 
    P_UnArchiveWorld (); 
    P_UnArchiveThinkers (); 
    P_UnArchiveSpecials (); 
    P_RestoreTargets (); // [crispy] restore mobj->target and mobj->tracer pointers
 
    if (!P_ReadSaveGameEOF())
	I_Error ("Bad savegame");

    // [crispy] read more extended savegame data
    P_ReadExtendedSaveGameData(1);

    fclose(save_stream);
    
    if (setsizeneeded)
	R_ExecuteSetViewSize ();
    
    // draw the pattern into the back screen
    R_FillBackScreen ();   

    // [crispy] if the player is dead in this savegame,
    // do not consider it for reload
    if (players[consoleplayer].health <= 0)
	G_ClearSavename();

    // [crisy] once loaded from the command line,
    // the next savegame will be loaded from the menu
    startloadgame = -1;
} 
 

//
// G_SaveGame
// Called by the menu task.
// Description is a 24 byte text string 
//
void
G_SaveGame
( int	slot,
  char*	description )
{
    savegameslot = slot;
    M_StringCopy(savedescription, description, sizeof(savedescription));
    sendsave = true;
}

void G_DoSaveGame (void) 
{ 
    char *savegame_file;
    char *temp_savegame_file;
    char *recovery_savegame_file;

    recovery_savegame_file = NULL;
    temp_savegame_file = P_TempSaveGameFile();
    savegame_file = P_SaveGameFile(savegameslot);

    // Open the savegame file for writing.  We write to a temporary file
    // and then rename it at the end if it was successfully written.
    // This prevents an existing savegame from being overwritten by
    // a corrupted one, or if a savegame buffer overrun occurs.
    save_stream = M_fopen(temp_savegame_file, "wb");

    if (save_stream == NULL)
    {
        // Failed to save the game, so we're going to have to abort. But
        // to be nice, save to somewhere else before we call I_Error().
        recovery_savegame_file = M_TempFile("recovery.dsg");
        save_stream = M_fopen(recovery_savegame_file, "wb");
        if (save_stream == NULL)
        {
            I_Error("Failed to open either '%s' or '%s' to write savegame.",
                    temp_savegame_file, recovery_savegame_file);
        }
    }

    savegame_error = false;

    P_WriteSaveGameHeader(savedescription);

    // [crispy] some logging when saving
    {
	const int ltime = leveltime / TICRATE,
	          ttime = (totalleveltimes + leveltime) / TICRATE;
	extern const char *skilltable[];

	fprintf(stderr, "G_DoSaveGame: Episode %d, Map %d, %s, Time %d:%02d:%02d, Total %d:%02d:%02d.\n",
	        gameepisode, gamemap, skilltable[BETWEEN(0,5,(int) gameskill+1)],
	        ltime/3600, (ltime%3600)/60, ltime%60,
	        ttime/3600, (ttime%3600)/60, ttime%60);
    }

    P_ArchivePlayers ();
    P_ArchiveWorld ();
    P_ArchiveThinkers ();
    P_ArchiveSpecials ();

    P_WriteSaveGameEOF();
    // [crispy] write extended savegame data
    P_WriteExtendedSaveGameData();

    // [crispy] unconditionally disable savegame and demo limits
    /*
    // Enforce the same savegame size limit as in Vanilla Doom,
    // except if the vanilla_savegame_limit setting is turned off.

    if (vanilla_savegame_limit && ftell(save_stream) > SAVEGAMESIZE)
    {
        I_Error("Savegame buffer overrun");
    }
    */

    // Finish up, close the savegame file.

    fclose(save_stream);

    if (recovery_savegame_file != NULL)
    {
        // We failed to save to the normal location, but we wrote a
        // recovery file to the temp directory. Now we can bomb out
        // with an error.
        I_Error("Failed to open savegame file '%s' for writing.\n"
                "But your game has been saved to '%s' for recovery.",
                temp_savegame_file, recovery_savegame_file);
    }

    // Now rename the temporary savegame file to the actual savegame
    // file, overwriting the old savegame if there was one there.

    M_remove(savegame_file);
    M_rename(temp_savegame_file, savegame_file);

    gameaction = ga_nothing;
    M_StringCopy(savedescription, "", sizeof(savedescription));
    M_StringCopy(savename, savegame_file, sizeof(savename));

    players[consoleplayer].message = DEH_String(GGSAVED);

    // draw the pattern into the back screen
    R_FillBackScreen ();
}
 

//
// G_InitNew
// Can be called by the startup code or the menu task,
// consoleplayer, displayplayer, playeringame[] should be set. 
//
skill_t	d_skill; 
int     d_episode; 
int     d_map; 
 
void
G_DeferedInitNew
( skill_t	skill,
  int		episode,
  int		map) 
{ 
    d_skill = skill; 
    d_episode = episode; 
    d_map = map; 
    G_ClearSavename();
    gameaction = ga_newgame; 
#ifdef __LIBRETRO__
    newgame_keepplayers = true;
#endif

    // [crispy] if a new game is started during demo recording, start a new demo
    if (demorecording)
    {
	// [crispy] reset IDDT cheat when re-starting map during demo recording
	void AM_ResetIDDTcheat (void);
	AM_ResetIDDTcheat();

	G_CheckDemoStatus();
	Z_Free(demoname);

#ifdef __LIBRETRO__
	// [AYCDoom] a new demo file in the demos folder
	G_RecordNewDemo(localplayers);
#else
	G_RecordDemo(orig_demoname);
#endif

	// [crispy] update required for recording e. g. when gotonextlevel was used
	gamemap = d_map;
	gameepisode = d_episode;
#ifdef __LIBRETRO__
	// [AYCDoom] episode 1 for MAPxx levels, as G_InitNew() makes it (the
	// IDCLEV cheat gives 0)
	if (gameepisode < 1)
	{
	    gameepisode = 1;
	}
#endif

	G_BeginRecording();
    }
} 


void G_DoNewGame (void) 
{
    int i;
#ifdef __LIBRETRO__
    // [AYCDoom] restarting or skipping a level keeps the players of the
    // game in progress; any other new game is single player (a local
    // multiplayer game starts from Setup's Level Warp, d_main.c)
    int numplayers = 1;
    int gamemode = 0;

    G_LeaveDemoPlayback();

    // (a demo being recorded starts a new one, G_DeferedInitNew)
    if (newgame_keepplayers && (usergame || demorecording) && !demoplayback)
    {
        numplayers = localplayers;
        gamemode = deathmatch;
    }
    else
    {
        // Level Warp's time and frag limits end with its game
        timelimit = 0;
        fraglimit = 0;
    }

    newgame_keepplayers = false;
#endif
    demoplayback = false; 
    netdemo = false;
    netgame = false;
    deathmatch = false;
    // [crispy] reset game speed after demo fast-forward
    singletics = false;
    for (i = 1; i < MAXPLAYERS; i++)
	playeringame[i] = 0;
    // [crispy] do not reset -respawn, -fast and -nomonsters parameters
    /*
    respawnparm = false;
    fastparm = false;
    nomonsters = false;
    */
    consoleplayer = 0;
#ifdef __LIBRETRO__
    G_SetLocalPlayers(numplayers, gamemode);
#endif
    G_InitNew (d_skill, d_episode, d_map); 
    gameaction = ga_nothing; 
} 

#ifdef __LIBRETRO__
// [AYCDoom] a new game started from the main menu: single player, and
// Setup's Local players and Game mode go back to 1 and Co-operative
void G_DeferedInitNewGame (skill_t skill, int episode, int map)
{
    G_DeferedInitNew(skill, episode, map);
    newgame_keepplayers = false;
    local_players = 1;
    local_gamemode = 0;
}
#endif


void
G_InitNew
( skill_t	skill,
  int		episode,
  int		map )
{
    const char *skytexturename;
    int             i;
    // [crispy] make sure "fast" parameters are really only applied once
    static boolean fast_applied;

    if (paused)
    {
	paused = false;
	S_ResumeSound ();
    }

    /*
    // Note: This commented-out block of code was added at some point
    // between the DOS version(s) and the Doom source release. It isn't
    // found in disassemblies of the DOS version and causes IDCLEV and
    // the -warp command line parameter to behave differently.
    // This is left here for posterity.

    // This was quite messy with SPECIAL and commented parts.
    // Supposedly hacks to make the latest edition work.
    // It might not work properly.
    if (episode < 1)
      episode = 1;

    if ( gamemode == retail )
    {
      if (episode > 4)
	episode = 4;
    }
    else if ( gamemode == shareware )
    {
      if (episode > 1)
	   episode = 1;	// only start episode 1 on shareware
    }
    else
    {
      if (episode > 3)
	episode = 3;
    }
    */

    if (skill > sk_nightmare)
	skill = sk_nightmare;

  // [crispy] if NRFTL is not available, "episode 2" may mean The Master Levels ("episode 3")
  if (gamemode == commercial)
  {
    if (episode < 1)
      episode = 1;
    else
    if (episode == 2 && !crispy->havenerve)
      episode = crispy->havemaster ? 3 : 1;
  }

  // [crispy] only fix episode/map if it doesn't exist
  if (P_GetNumForMap(episode, map, false) < 0)
  {
    if (gameversion >= exe_ultimate)
    {
        if (episode == 0)
        {
            episode = 4;
        }
    }
    else
    {
        if (episode < 1)
        {
            episode = 1;
        }
        if (episode > 3)
        {
            episode = 3;
        }
    }

    if (episode > 1 && gamemode == shareware)
    {
        episode = 1;
    }

    if (map < 1)
	map = 1;

    if ( (map > 9)
	 && ( gamemode != commercial) )
    {
      // [crispy] support E1M10 "Sewers"
      if (!crispy->havee1m10 || episode != 1)
      map = 9;
      else
      map = 10;
    }
  }

    M_ClearRandom ();

    // [crispy] Spider Mastermind gets increased health in Sigil II. Normally
    // the Sigil II DEH handles this, but we don't load the DEH if the WAD gets
    // sideloaded.
    if (crispy->havesigil2 && crispy->havesigil2 != (char *)-1)
    {
        mobjinfo[MT_SPIDER].spawnhealth = (episode == 6) ? 9000 : 3000;
    }

    if (skill == sk_nightmare || respawnparm )
	respawnmonsters = true;
    else
	respawnmonsters = false;

    // [crispy] make sure "fast" parameters are really only applied once
    if ((fastparm || skill == sk_nightmare) && !fast_applied)
    {
	for (i=S_SARG_RUN1 ; i<=S_SARG_PAIN2 ; i++)
	    // [crispy] Fix infinite loop caused by Demon speed bug
	    if (states[i].tics > 1)
	    {
	    states[i].tics >>= 1;
	    }
	mobjinfo[MT_BRUISERSHOT].speed = 20*FRACUNIT;
	mobjinfo[MT_HEADSHOT].speed = 20*FRACUNIT;
	mobjinfo[MT_TROOPSHOT].speed = 20*FRACUNIT;
	fast_applied = true;
    }
    else if (!fastparm && skill != sk_nightmare && fast_applied)
    {
	for (i=S_SARG_RUN1 ; i<=S_SARG_PAIN2 ; i++)
	    states[i].tics <<= 1;
	mobjinfo[MT_BRUISERSHOT].speed = 15*FRACUNIT;
	mobjinfo[MT_HEADSHOT].speed = 10*FRACUNIT;
	mobjinfo[MT_TROOPSHOT].speed = 10*FRACUNIT;
	fast_applied = false;
    }

    // force players to be initialized upon first level load
    for (i=0 ; i<MAXPLAYERS ; i++)
	players[i].playerstate = PST_REBORN;

    usergame = true;                // will be set false if a demo
    paused = false;
    demoplayback = false;
    automapactive = false;
    viewactive = true;
    gameepisode = episode;
    gamemap = map;
    gameskill = skill;

    // [crispy] CPhipps - total time for all completed levels
    totalleveltimes = 0;
    defdemotics = 0;
    demostarttic = gametic; // [crispy] fix revenant internal demo bug

    // Set the sky to use.
    //
    // Note: This IS broken, but it is how Vanilla Doom behaves.
    // See http://doomwiki.org/wiki/Sky_never_changes_in_Doom_II.
    //
    // Because we set the sky here at the start of a game, not at the
    // start of a level, the sky texture never changes unless we
    // restore from a saved game.  This was fixed before the Doom
    // source release, but this IS the way Vanilla DOS Doom behaves.

    if (gamemode == commercial)
    {
        skytexturename = DEH_String("SKY3");
        skytexture = R_TextureNumForName(skytexturename);
        if (gamemap < 21)
        {
            skytexturename = DEH_String(gamemap < 12 ? "SKY1" : "SKY2");
            skytexture = R_TextureNumForName(skytexturename);
        }
    }
    else
    {
        switch (gameepisode)
        {
          default:
          case 1:
            skytexturename = "SKY1";
            break;
          case 2:
            skytexturename = "SKY2";
            break;
          case 3:
            skytexturename = "SKY3";
            break;
          case 4:        // Special Edition sky
            skytexturename = "SKY4";
            break;
          case 5:        // [crispy] Sigil
            skytexturename = "SKY5_ZD";
            if (R_CheckTextureNumForName(DEH_String(skytexturename)) == -1)
            {
                skytexturename = "SKY3";
            }
            break;
          case 6:        // [crispy] Sigil II
            skytexturename = "SKY6_ZD";
            if (R_CheckTextureNumForName(DEH_String(skytexturename)) == -1)
            {
                skytexturename = "SKY3";
            }
            break;
        }
        skytexturename = DEH_String(skytexturename);
        skytexture = R_TextureNumForName(skytexturename);
    }

    G_DoLoadLevel ();
}


//
// DEMO RECORDING 
// 
#define DEMOMARKER		0x80

// [crispy] demo progress bar and timer widget
int defdemotics = 0, deftotaldemotics;
// [crispy] moved here
static const char *defdemoname;

void G_ReadDemoTiccmd (ticcmd_t* cmd) 
{ 
#ifdef __LIBRETRO__
    if ((demo_play_end != NULL && demo_play_end - demo_p < (longtics ? 5 : 4))
     || *demo_p == DEMOMARKER)
#else
    if (*demo_p == DEMOMARKER) 
#endif
    {
	last_cmd = cmd; // [crispy] remember last cmd to track joins

	// end of demo data stream 
	G_CheckDemoStatus (); 
	return; 
    } 

    // [crispy] if demo playback is quit by pressing 'q',
    // stay in the game, hand over controls to the player and
    // continue recording the demo under a different name
    if (gamekeydown[key_demo_quit] && singledemo && !netgame)
    {
	byte *actualbuffer = demobuffer;
	char *actualname = M_StringDuplicate(defdemoname);

	gamekeydown[key_demo_quit] = false;

	// [crispy] update turning resolution when joining a demo
	// based upon longtics info taken from record
	lowres_turn = !longtics;

	// [crispy] redraw status bar to get rid of demo progress bar
	ST_Drawer(viewheight == SCREENHEIGHT, true);

	// [crispy] find a new name for the continued demo
#ifdef __LIBRETRO__
	// [AYCDoom] in the demos folder; the demo file read is the buffer
	// of the demo recording now
	G_RecordNewDemo(1);
	demo_file_buffer = NULL;
#else
	G_RecordDemo(actualname);
#endif
	free(actualname);

	// [crispy] discard the newly allocated demo buffer
	Z_Free(demobuffer);
	demobuffer = actualbuffer;

	last_cmd = cmd; // [crispy] remember last cmd to track joins

	// [crispy] continue recording
	G_CheckDemoStatus();
	return;
    }

    cmd->forwardmove = ((signed char)*demo_p++); 
    cmd->sidemove = ((signed char)*demo_p++); 

    // If this is a longtics demo, read back in higher resolution

    if (longtics)
    {
        cmd->angleturn = *demo_p++;
        cmd->angleturn |= (*demo_p++) << 8;
    }
    else
    {
        cmd->angleturn = ((unsigned char) *demo_p++)<<8; 
    }

    cmd->buttons = (unsigned char)*demo_p++; 
} 

// Increase the size of the demo buffer to allow unlimited demos

static void IncreaseDemoBuffer(void)
{
    int current_length;
    byte *new_demobuffer;
    byte *new_demop;
    int new_length;

    // Find the current size

    current_length = demoend - demobuffer;
    
    // Generate a new buffer twice the size
    new_length = current_length * 2;
    
    new_demobuffer = Z_Malloc(new_length, PU_STATIC, 0);
    new_demop = new_demobuffer + (demo_p - demobuffer);

    // Copy over the old data

    memcpy(new_demobuffer, demobuffer, current_length);

    // Free the old buffer and point the demo pointers at the new buffer.

    Z_Free(demobuffer);

    demobuffer = new_demobuffer;
    demo_p = new_demop;
    demoend = demobuffer + new_length;
}

void G_WriteDemoTiccmd (ticcmd_t* cmd) 
{ 
    byte *demo_start;

    if (gamekeydown[key_demo_quit])           // press q to end demo recording 
#ifdef __LIBRETRO__
    {
	// [AYCDoom] the demo is saved, and the game goes on to setup
	G_CheckDemoStatus ();
	return;
    }
#else
	G_CheckDemoStatus (); 
#endif

    demo_start = demo_p;

    *demo_p++ = cmd->forwardmove; 
    *demo_p++ = cmd->sidemove; 

    // If this is a longtics demo, record in higher resolution
 
    if (longtics)
    {
        *demo_p++ = (cmd->angleturn & 0xff);
        *demo_p++ = (cmd->angleturn >> 8) & 0xff;
    }
    else
    {
        *demo_p++ = cmd->angleturn >> 8; 
    }

    *demo_p++ = cmd->buttons; 

    // reset demo pointer back
    demo_p = demo_start;

#ifdef __LIBRETRO__
    // [AYCDoom] "Vanilla Demo Limit" core option: the demo ends when the
    // original's demo buffer (-maxdemo, 128 KiB) would be full
    if (vanilla_demo_limit && demo_p - demobuffer > demo_max_size - 16)
    {
        demo_limit_reached = true;
        G_CheckDemoStatus ();
        return;
    }
#endif

    if (demo_p > demoend - 16)
    {
        // [crispy] unconditionally disable savegame and demo limits
        /*
        if (vanilla_demo_limit)
        {
            // no more space 
            G_CheckDemoStatus (); 
            return; 
        }
        else
        */
        {
            // Vanilla demo limit disabled: unlimited
            // demo lengths!

            IncreaseDemoBuffer();
        }
    } 
	
    G_ReadDemoTiccmd (cmd);         // make SURE it is exactly the same 
} 
 
 
 
//
// G_RecordDemo
//
void G_RecordDemo (const char *name)
{
    size_t demoname_size;
    int i;
    int maxsize;

    // [crispy] demo file name suffix counter
    static unsigned int j = 0;
    FILE *fp = NULL;

    // [crispy] the name originally chosen for the demo, i.e. without "-00000"
    if (!orig_demoname)
    {
	orig_demoname = name;
    }

    usergame = false;
    demoname_size = strlen(name) + 5 + 6; // [crispy] + 6 for "-00000"
    demoname = Z_Malloc(demoname_size, PU_STATIC, NULL);
    M_snprintf(demoname, demoname_size, "%s.lmp", name);

    // [crispy] prevent overriding demos by adding a file name suffix
    for ( ; j <= 99999 && (fp = fopen(demoname, "rb")) != NULL; j++)
    {
	M_snprintf(demoname, demoname_size, "%s-%05d.lmp", name, j);
	fclose (fp);
    }

    maxsize = 0x20000;

    //!
    // @arg <size>
    // @category demo
    // @vanilla
    //
    // Specify the demo buffer size (KiB)
    //

    i = M_CheckParmWithArgs("-maxdemo", 1);
    if (i)
	maxsize = atoi(myargv[i+1])*1024;
    demobuffer = Z_Malloc (maxsize,PU_STATIC,NULL); 
    demoend = demobuffer + maxsize;
#ifdef __LIBRETRO__
    demo_max_size = maxsize;
    // [AYCDoom] (no end of a demo that played: the demo being recorded is
    // read back as it is written, G_ReadDemoTiccmd)
    demo_play_end = NULL;
#endif
	
    demorecording = true; 
} 

// Get the demo version code appropriate for the version set in gameversion.
int G_VanillaVersionCode(void)
{
    switch (gameversion)
    {
        case exe_doom_1_666:
            return 106;
        case exe_doom_1_7:
            return 107;
        case exe_doom_1_8:
            return 108;
        case exe_doom_1_9:
        default:  // All other versions are variants on v1.9:
            return 109;
    }
}

void G_BeginRecording (void) 
{ 
    int             i; 

    demo_p = demobuffer;

    //!
    // @category demo
    //
    // Record a high resolution "Doom 1.91" demo.
    //

    longtics = D_NonVanillaRecord(M_ParmExists("-longtics"),
                                  "Doom 1.91 demo format");

    // If not recording a longtics demo, record in low res
    lowres_turn = !longtics;

    if (longtics)
    {
        *demo_p++ = DOOM_191_VERSION;
    }
    else if (gameversion > exe_doom_1_2)
    {
        *demo_p++ = G_VanillaVersionCode();
    }

    *demo_p++ = gameskill; 
    *demo_p++ = gameepisode; 
    *demo_p++ = gamemap; 
    if (longtics || gameversion > exe_doom_1_2)
    {
        *demo_p++ = deathmatch; 
        *demo_p++ = respawnparm;
        *demo_p++ = fastparm;
        *demo_p++ = nomonsters;
        *demo_p++ = consoleplayer;
    }
	 
#ifdef __LIBRETRO__
    // [AYCDoom] vanilla's four players (no demo records players 5 to 16)
    for (i=0 ; i<VANILLA_MAXPLAYERS ; i++) 
#else
    for (i=0 ; i<MAXPLAYERS ; i++) 
#endif
	*demo_p++ = playeringame[i]; 		 

#ifdef __LIBRETRO__
    // [AYCDoom] a new demo: its own warnings, and a toast with its name
    num_demo_warnings = 0;
    demo_limit_reached = false;
    {
        char msg[256];

        M_snprintf(msg, sizeof(msg), "Recording demo: %s",
                   M_BaseName(demoname));
        LR_ShowMessage(msg, 240);
    }
#endif
} 

#ifdef __LIBRETRO__
// [AYCDoom] A new demo in the demos folder: [WAD]-[date_time]-[N]P.lmp.
static void G_RecordNewDemo (int numplayers)
{
    static char *basename = NULL;
    char *name = LR_NewDemoName(numplayers);

    free(basename);
    basename = name != NULL ? name : M_StringDuplicate("aycdoom-demo");
    orig_demoname = basename;

    G_RecordDemo(basename);
}

// [AYCDoom] Setup's "Record a demo": a new game, recorded as vanilla DOOM
// records it whatever the core options say. Vanilla's turning (low
// resolution, G_BeginRecording), no time limit (no demo has one), and the
// Vanilla-Breaking options, Fix Intermission Delay and what local
// multiplayer adds off while a demo records (CheckCrispySingleplayer() and
// the demorecording checks); G_CheckVanillaRecording() keeps an eye on it.
void G_LibretroRecordDemo (int skill, int episode, int map, int numplayers,
                           int gamemode)
{
    timelimit = 0;
    fraglimit = 0;
    G_SetLocalPlayers(BETWEEN(1, VANILLA_MAXPLAYERS, numplayers),
                      BETWEEN(0, 2, gamemode));
    G_RecordNewDemo(localplayers);
    G_InitNew(skill, episode, map);
    G_BeginRecording();
}
#endif
 

//
// G_PlayDemo 
//

 
void G_DeferedPlayDemo(const char *name)
{ 
    defdemoname = name; 
    gameaction = ga_playdemo; 

    // [crispy] fast-forward demo up to the desired map
    // in demo warp mode or to the end of the demo in continue mode
    if (crispy->demowarp || demorecording)
    {
	nodrawers = true;
	singletics = true;
    }
} 

// Generate a string describing a demo version

static const char *DemoVersionDescription(int version)
{
    static char resultbuf[16];

    switch (version)
    {
        case 104:
            return "v1.4";
        case 105:
            return "v1.5";
        case 106:
            return "v1.6/v1.666";
        case 107:
            return "v1.7/v1.7a";
        case 108:
            return "v1.8";
        case 109:
            return "v1.9";
        case 111:
            return "v1.91 hack demo?";
        default:
            break;
    }

    // Unknown version.  Perhaps this is a pre-v1.4 IWAD?  If the version
    // byte is in the range 0-4 then it can be a v1.0-v1.2 demo.

    if (version >= 0 && version <= 4)
    {
        return "v1.0/v1.1/v1.2";
    }
    else
    {
        M_snprintf(resultbuf, sizeof(resultbuf),
                   "%i.%i (unknown)", version / 100, version % 100);
        return resultbuf;
    }
}

void G_DoPlayDemo (void)
{
    skill_t skill;
    int i, lumpnum, episode, map;
    int demoversion;
    boolean olddemo = false;
    int lumplength; // [crispy]

    // [crispy] in demo continue mode free the obsolete demo buffer
    // of size 'maxsize' previously allocated in G_RecordDemo()
    if (demorecording)
    {
        Z_Free(demobuffer);
    }

#ifdef __LIBRETRO__
    // [AYCDoom] the demo file of Setup's "Replay a demo" (again, if the
    // level is restarted while it plays): lumpnum -1
    if (demo_file_buffer != NULL)
    {
        lumpnum = -1;
        gameaction = ga_nothing;
        demobuffer = demo_file_buffer;
        lumplength = demo_file_length;
        demo_is_file = true;
    }
    else
    {
    lumpnum = W_GetNumForName(defdemoname);
    gameaction = ga_nothing;
    demobuffer = W_CacheLumpNum(lumpnum, PU_STATIC);
    lumplength = W_LumpLength(lumpnum);
    }
    demo_p = demobuffer;
    demo_play_end = demobuffer + lumplength;

    // no demo has Level Warp's time and frag limits (p_spec.c), whatever
    // game came before it
    timelimit = 0;
    fraglimit = 0;

    // [crispy] ignore empty demo lumps
    if (lumplength < 0xd)
    {
	if (lumpnum < 0)
	{
	    LR_ShowMessage("This demo has nothing in it.", 300);
	}
	demoplayback = true;
	G_CheckDemoStatus();
	return;
    }
#else
    lumpnum = W_GetNumForName(defdemoname);
    gameaction = ga_nothing;
    demobuffer = W_CacheLumpNum(lumpnum, PU_STATIC);
    demo_p = demobuffer;

    // [crispy] ignore empty demo lumps
    lumplength = W_LumpLength(lumpnum);
    if (lumplength < 0xd)
    {
	demoplayback = true;
	G_CheckDemoStatus();
	return;
    }
#endif

    demoversion = *demo_p++;

    if (demoversion >= 0 && demoversion <= 4)
    {
        olddemo = true;
        demo_p--;
    }

    longtics = false;

    // Longtics demos use the modified format that is generated by cph's
    // hacked "v1.91" doom exe. This is a non-vanilla extension.
#ifdef __LIBRETRO__
    // [AYCDoom] (a demo file plays in either format)
    if (lumpnum < 0 ? demoversion == DOOM_191_VERSION :
        D_NonVanillaPlayback(demoversion == DOOM_191_VERSION, lumpnum,
                             "Doom 1.91 demo format"))
#else
    if (D_NonVanillaPlayback(demoversion == DOOM_191_VERSION, lumpnum,
                             "Doom 1.91 demo format"))
#endif
    {
        longtics = true;
    }
    else if (demoversion != G_VanillaVersionCode() &&
             !(gameversion <= exe_doom_1_2 && olddemo))
    {
        const char *message = "Demo is from a different game version!\n"
                              "(read %i, should be %i)\n"
                              "\n"
                              "*** You may need to upgrade your version "
                                  "of Doom to v1.9. ***\n"
                              "    See: https://www.doomworld.com/classicdoom"
                                        "/info/patches.php\n"
                              "    This appears to be %s.";

#ifdef __LIBRETRO__
        // [AYCDoom] Setup's demo: a toast, and back to setup
        if (singledemo && lumpnum >= 0)
#else
        if (singledemo)
#endif
        I_Error(message, demoversion, G_VanillaVersionCode(),
                         DemoVersionDescription(demoversion));
        // [crispy] make non-fatal
        else
        {
        fprintf(stderr, message, demoversion, G_VanillaVersionCode(),
                         DemoVersionDescription(demoversion));
	fprintf(stderr, "\n");
#ifdef __LIBRETRO__
	if (lumpnum < 0)
	{
	    char toast[128];

	    M_snprintf(toast, sizeof(toast), "This demo is from another "
	               "version of DOOM (%s), the game plays v1.9 demos.",
	               DemoVersionDescription(demoversion));
	    LR_ShowMessage(toast, 400);
	}
#endif
	demoplayback = true;
	G_CheckDemoStatus();
	return;
        }
    }

    skill = *demo_p++; 
    episode = *demo_p++; 
    map = *demo_p++; 
    if (!olddemo)
    {
        deathmatch = *demo_p++;
        respawnparm = *demo_p++;
        fastparm = *demo_p++;
        nomonsters = *demo_p++;
        consoleplayer = *demo_p++;
    }
    else
    {
        deathmatch = 0;
        respawnparm = 0;
        fastparm = 0;
        nomonsters = 0;
        consoleplayer = 0;
    }
    

#ifdef __LIBRETRO__
    // [AYCDoom] a demo is not a local multiplayer game
    localplayers = 1;
    netgame = false;
#endif
        
#ifdef __LIBRETRO__
    // [AYCDoom] vanilla's four players
    for (i=0 ; i<MAXPLAYERS ; i++) 
	playeringame[i] = i < VANILLA_MAXPLAYERS ? *demo_p++ : false; 
#else
    for (i=0 ; i<MAXPLAYERS ; i++) 
	playeringame[i] = *demo_p++; 
#endif

    if (playeringame[1] || M_CheckParm("-solo-net") > 0
                        || M_CheckParm("-netdemo") > 0)
    {
	netgame = true;
	netdemo = true;
	// [crispy] impossible to continue a multiplayer demo
	demorecording = false;
    }

    // don't spend a lot of time in loadlevel 
    precache = false;
    // [crispy] support playing demos from savegames
    if (startloadgame >= 0)
    {
	M_StringCopy(savename, P_SaveGameFile(startloadgame), sizeof(savename));
	G_DoLoadGame();
    }
    else
    {
    G_InitNew (skill, episode, map); 
    }
    precache = true; 
    starttime = I_GetTime (); 
    demostarttic = gametic; // [crispy] fix revenant internal demo bug

    usergame = false; 
    demoplayback = true; 
    // [crispy] update the "singleplayer" variable
    CheckCrispySingleplayer(!demorecording && !demoplayback && !netgame);

    // [crispy] demo progress bar
    {
	int i, numplayersingame = 0;
	byte *demo_ptr = demo_p;

	for (i = 0; i < MAXPLAYERS; i++)
	{
	    if (playeringame[i])
	    {
		numplayersingame++;
	    }
	}

	deftotaldemotics = defdemotics = 0;

#ifdef __LIBRETRO__
	while ((demo_ptr - demobuffer) < lumplength && *demo_ptr != DEMOMARKER)
#else
	while (*demo_ptr != DEMOMARKER && (demo_ptr - demobuffer) < lumplength)
#endif
	{
	    demo_ptr += numplayersingame * (longtics ? 5 : 4);
	    deftotaldemotics++;
	}
    }
} 

#ifdef __LIBRETRO__
// [AYCDoom] Setup's "Replay a demo": a demo file, after which the core goes
// back to setup (G_CheckDemoStatus).
void G_LibretroPlayDemo (const char *path)
{
    static char *name = NULL;
    FILE *f;
    long length = -1;
    byte *data = NULL;

    f = M_fopen(path, "rb");

    if (f != NULL && fseek(f, 0, SEEK_END) == 0)
    {
        length = ftell(f);
    }

    if (length > 0 && fseek(f, 0, SEEK_SET) == 0)
    {
        data = Z_Malloc(length, PU_STATIC, NULL);

        if (fread(data, 1, length, f) != (size_t) length)
        {
            Z_Free(data);
            data = NULL;
        }
    }

    if (f != NULL)
    {
        fclose(f);
    }

    if (data == NULL)
    {
        char toast[256];

        // an empty file (0 bytes) is not played
        M_snprintf(toast, sizeof(toast),
                   length == 0 ? "This demo has nothing in it: %s"
                               : "The demo could not be read: %s",
                   M_BaseName(path));
        LR_ShowMessage(toast, 300);
        demo_to_setup = true;
        return;
    }

    free(name);
    name = M_StringDuplicate(path);
    defdemoname = name;

    if (demo_file_buffer != NULL)
    {
        Z_Free(demo_file_buffer);
    }

    demo_file_buffer = data;
    demo_file_length = (int) length;
    timelimit = 0;
    fraglimit = 0;
    singledemo = true;
    G_DoPlayDemo();
}
#endif

//
// G_TimeDemo 
//
void G_TimeDemo (char* name) 
{
    //!
    // @category video
    // @vanilla
    //
    // Disable rendering the screen entirely.
    //

    nodrawers = M_CheckParm ("-nodraw");

    timingdemo = true; 
    singletics = true; 

    defdemoname = name; 
    gameaction = ga_playdemo; 
} 
 
#define DEMO_FOOTER_SEPARATOR "\n"
#define NUM_DEMO_FOOTER_LUMPS 4

static size_t WriteCmdLineLump(MEMFILE *stream)
{
    int i;
    long pos;
    char *tmp, **filenames;

    filenames = W_GetWADFileNames();

    pos = mem_ftell(stream);

    tmp = M_StringJoin("-iwad \"", M_BaseName(filenames[0]), "\"", NULL);
    mem_fputs(tmp, stream);
    free(tmp);

    if (filenames[1])
    {
        mem_fputs(" -file", stream);

        for (i = 1; filenames[i]; i++)
        {
            tmp = M_StringJoin(" \"", M_BaseName(filenames[i]), "\"", NULL);
            mem_fputs(tmp, stream);
            free(tmp);
        }
    }

    filenames = DEH_GetFileNames();

    if (filenames)
    {
        mem_fputs(" -deh", stream);

        for (i = 0; filenames[i]; i++)
        {
            tmp = M_StringJoin(" \"", M_BaseName(filenames[i]), "\"", NULL);
            mem_fputs(tmp, stream);
            free(tmp);
        }
    }

    switch (gameversion)
    {
        case exe_doom_1_2:
            mem_fputs(" -complevel 0", stream);
            break;
        case exe_doom_1_666:
            mem_fputs(" -complevel 1", stream);
            break;
        case exe_doom_1_9:
            mem_fputs(" -complevel 2", stream);
            break;
        case exe_ultimate:
            mem_fputs(" -complevel 3", stream);
            break;
        case exe_final:
            mem_fputs(" -complevel 4", stream);
            break;
        default:
            break;
    }

    if (M_CheckParm("-solo-net"))
    {
        mem_fputs(" -solo-net", stream);
    }

    if (M_CheckParm("-coop_spawns"))
    {
        mem_fputs(" -coop_spawns", stream);
    }

    return mem_ftell(stream) - pos;
}

static long WriteFileInfo(const char *name, size_t size, long filepos,
                          MEMFILE *stream)
{
    filelump_t fileinfo = { 0 };

    fileinfo.filepos = LONG(filepos);
    fileinfo.size = LONG(size);

    if (name)
    {
        size_t len = strnlen(name, 8);
        if (len < 8)
        {
            len++;
        }
        memcpy(fileinfo.name, name, len);
    }

    mem_fwrite(&fileinfo, 1, sizeof(fileinfo), stream);

    filepos += size;
    return filepos;
}

static void G_AddDemoFooter(void)
{
    byte *data;
    size_t size;
    long filepos;

    MEMFILE *stream = mem_fopen_write();

    wadinfo_t header = { "PWAD" };
    header.numlumps = LONG(NUM_DEMO_FOOTER_LUMPS);
    mem_fwrite(&header, 1, sizeof(header), stream);

    mem_fputs(PACKAGE_STRING, stream);
    mem_fputs(DEMO_FOOTER_SEPARATOR, stream);
    size = WriteCmdLineLump(stream);
    mem_fputs(DEMO_FOOTER_SEPARATOR, stream);

    header.infotableofs = LONG(mem_ftell(stream));
    mem_fseek(stream, 0, MEM_SEEK_SET);
    mem_fwrite(&header, 1, sizeof(header), stream);
    mem_fseek(stream, 0, MEM_SEEK_END);

    filepos = sizeof(wadinfo_t);
    filepos = WriteFileInfo("PORTNAME", strlen(PACKAGE_STRING), filepos, stream);
    filepos = WriteFileInfo(NULL, strlen(DEMO_FOOTER_SEPARATOR), filepos, stream);
    filepos = WriteFileInfo("CMDLINE", size, filepos, stream);
    WriteFileInfo(NULL, strlen(DEMO_FOOTER_SEPARATOR), filepos, stream);

    mem_get_buf(stream, (void **)&data, &size);

    while (demo_p > demoend - size)
    {
        IncreaseDemoBuffer();
    }

    memcpy(demo_p, data, size);
    demo_p += size;

    mem_fclose(stream);
}
 
/* 
=================== 
= 
= G_CheckDemoStatus 
= 
= Called after a death or level completion to allow demos to be cleaned up 
= Returns true if a new demo loop action will take place 
=================== 
*/ 
 
boolean G_CheckDemoStatus (void) 
{ 
    int             endtime; 
    int             i;

    // [crispy] catch the last cmd to track joins
    ticcmd_t* cmd = last_cmd;
    last_cmd = NULL;

    if (timingdemo) 
    { 
        float fps;
        int realtics;

	endtime = I_GetTime (); 
        realtics = endtime - starttime;
        fps = ((float) gametic * TICRATE) / realtics;

        // Prevent recursive calls
        timingdemo = false;
        demoplayback = false;

	I_Error ("timed %i gametics in %i realtics (%f fps)",
                 gametic, realtics, fps);
    } 
	 
    if (demoplayback) 
    { 
#ifdef __LIBRETRO__
        // [AYCDoom] a demo file of setup: its memory, unless it is the
        // buffer of the demo recording on from it now (demo join)
        if (!demo_is_file)
        {
            W_ReleaseLumpName(defdemoname);
        }
        else if (demo_file_buffer != NULL)
        {
            Z_Free(demo_file_buffer);
            demo_file_buffer = NULL;
        }
        demo_is_file = false;
#else
        W_ReleaseLumpName(defdemoname);
#endif
	demoplayback = false; 
	netdemo = false;
	netgame = false;
	deathmatch = false;
	for (i = 1; i < MAXPLAYERS; i++)
	    playeringame[i] = 0;
	// [crispy] leave game parameters intact when continuing a demo
	if (!demorecording)
	{
	respawnparm = false;
	fastparm = false;
	nomonsters = false;
	}
	consoleplayer = 0;
        
        // [crispy] in demo continue mode increase the demo buffer and
        // continue recording once we are done with playback
        if (demorecording)
        {
            demoend = demo_p;
            IncreaseDemoBuffer();

            nodrawers = false;
            singletics = false;

            // [crispy] start music for the current level
            if (gamestate == GS_LEVEL)
            {
                S_Start();
            }

            // [crispy] record demo join
            if (cmd != NULL)
            {
                cmd->buttons |= BT_JOIN;
            }

            return true;
        }

        if (singledemo) 
#ifdef __LIBRETRO__
        {
            // [AYCDoom] Setup's "Replay a demo": back to setup
            singledemo = false;
            demo_to_setup = true;
        }
#else
            I_Quit (); 
#endif
        else 
            D_AdvanceDemo (); 

	return true; 
    } 
 
    if (demorecording) 
    { 
	boolean success;
	char *msg;

	*demo_p++ = DEMOMARKER; 
	G_AddDemoFooter();
	success = M_WriteFile (demoname, demobuffer, demo_p - demobuffer);
	msg = success ? "Demo %s recorded%c" : "Failed to record Demo %s%c";
	Z_Free (demobuffer); 
	demorecording = false; 
#ifdef __LIBRETRO__
	// [AYCDoom] a toast, and back to setup, unless a new game starts a
	// new demo; never an error that closes the game
	{
	    char toast[256];

	    M_snprintf(toast, sizeof(toast),
	               !success ? "The demo could not be saved: %s"
	               : demo_limit_reached ? "Demo saved (vanilla size limit "
	                                      "reached): %s"
	               : "Demo saved: %s", M_BaseName(demoname));
	    LR_ShowMessage(toast, 360);
	    fprintf(stderr, msg, demoname, '\n');
	    demo_limit_reached = false;

	    if (gameaction != ga_newgame)
	    {
	        demo_to_setup = true;
	    }
	}
#else
	// [crispy] if a new game is started during demo recording, start a new demo
	if (gameaction != ga_newgame)
	{
	    I_Error (msg, demoname, '\0');
	}
	else
	{
	    fprintf(stderr, msg, demoname, '\n');
	}
#endif
    } 
	 
    return false; 
} 
 
//
// G_DemoGotoNextLevel
// [crispy] fast forward to next level while demo playback
//

boolean demo_gotonextlvl;

void G_DemoGotoNextLevel (boolean start)
{
    // disable screen rendering while fast forwarding
    nodrawers = start;

    // switch to fast tics running mode if not in -timedemo
    if (!timingdemo)
    {
        singletics = start;
    }
} 
 
 
