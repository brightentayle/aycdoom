//
// Copyright(C) 1993-1996 Id Software, Inc.
// Copyright(C) 1993-2008 Raven Software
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

// G_game.c

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomdef.h"
#include "doomkeys.h"
#include "deh_str.h"
#include "i_input.h"
#include "i_joystick.h"
#include "i_timer.h"
#include "i_system.h"
#include "i_swap.h"
#include "m_argv.h"
#include "m_controls.h"
#include "m_misc.h"
#include "m_random.h"
#include "p_local.h"
#include "s_sound.h"
#include "v_video.h"

#include "deh_main.h" // [crispy] for demo footer
#include "memio.h"
#include "p_extsaveg.h" // [crispy] for extended savegame information
#ifdef __LIBRETRO__
#include "lr_split.h" // [AYCDoom] local multiplayer
#endif

// Macros

#define AM_STARTKEY     9

#define MLOOKUNIT 8 // [crispy] for mouselook
#define MLOOKUNITLOWRES 16 // [crispy] for mouselook when recording

// Functions

void G_ReadDemoTiccmd(ticcmd_t * cmd);
void G_WriteDemoTiccmd(ticcmd_t * cmd);
void G_PlayerReborn(int player);

void G_DoReborn(int playernum);

void G_DoLoadLevel(void);
void G_DoNewGame(void);
void G_DoPlayDemo(void);
void G_DoCompleted(void);
void G_DoVictory(void);
void G_DoWorldDone(void);
void G_DoSaveGame(void);

void D_PageTicker(void);
void D_AdvanceDemo(void);

static boolean InventoryMoveLeft();
static boolean InventoryMoveRight();

struct
{
    int type;   // mobjtype_t
    int speed[2];
} MonsterMissileInfo[] = {
    { MT_IMPBALL, { 10, 20 } },
    { MT_MUMMYFX1, { 9, 18 } },
    { MT_KNIGHTAXE, { 9, 18 } },
    { MT_REDAXE, { 9, 18 } },
    { MT_BEASTBALL, { 12, 20 } },
    { MT_WIZFX1, { 18, 24 } },
    { MT_SNAKEPRO_A, { 14, 20 } },
    { MT_SNAKEPRO_B, { 14, 20 } },
    { MT_HEADFX1, { 13, 20 } },
    { MT_HEADFX3, { 10, 18 } },
    { MT_MNTRFX1, { 20, 26 } },
    { MT_MNTRFX2, { 14, 20 } },
    { MT_SRCRFX1, { 20, 28 } },
    { MT_SOR2FX1, { 20, 28 } },
    { -1, { -1, -1 } }                 // Terminator
};

gameaction_t gameaction;
gamestate_t gamestate;
skill_t gameskill;
boolean respawnmonsters;
int gameepisode;
int gamemap;
int prevmap;

boolean paused;
boolean sendpause;              // send a pause event next tic
boolean sendsave;               // send a save event next tic
boolean usergame;               // ok to save / end game

boolean timingdemo;             // if true, exit with report on completion
boolean nodrawers = false; // [crispy] for the demowarp feature
int starttime;                  // for comparative timing purposes

boolean viewactive;

boolean deathmatch;             // only if started as net death
boolean netgame;                // only true if packets are broadcast
boolean playeringame[MAXPLAYERS];
player_t players[MAXPLAYERS];

int consoleplayer;              // player taking events and displaying
int displayplayer;              // view being displayed
int levelstarttic;              // gametic at level start
int totalkills, totalitems, totalsecret;        // for intermission
int totalleveltimes; // [crispy] total time for all completed levels

boolean finalintermission; // [crispy] track intermission at end of episode

int mouseSensitivity = 5;
int mouseSensitivity_x2 = 5;
int mouseSensitivity_y = 5;

char *demoname;
static const char *orig_demoname = NULL; // [crispy] the name originally chosen for the demo, i.e. without "-00000"
boolean demorecording;
boolean longtics;               // specify high resolution turning in demos
boolean lowres_turn;
boolean shortticfix;            // calculate lowres turning like doom
boolean demoplayback;
boolean netdemo;
boolean demoextend;
byte *demobuffer, *demo_p, *demoend;
#ifdef __LIBRETRO__
// [AYCDoom] The end of the demo that plays: one that stops short of its
// end marker ends there (G_ReadDemoTiccmd), rather than reading on past it.
static byte *demo_play_end;

// [AYCDoom] Setup's "Record a demo" and "Replay a demo": the demo file
// that plays, read whole (its lump number is -1), the demo of either is
// over (back to setup), and the "Vanilla Demo Limit" core option ended the
// demo being recorded at the size of the original's demo buffer.
static byte *demo_file_buffer;
static int demo_file_length;
static boolean demo_is_file;
static boolean demo_to_setup;
static boolean demo_limit_reached;
static int demo_max_size;

static void G_RecordNewDemo(skill_t skill, int episode, int map);
static void G_LeaveDemoPlayback(void);

// [AYCDoom] A demo being recorded loads its first level (G_RecordDemo), a
// demo played loads its first level (G_DoPlayDemo: netdemo set already,
// for the spawns of a demo of a local game, see p_setup.c).
static boolean demo_record_starting, demo_play_starting;
void G_NotVanillaInDemo(const char *what);
#endif
boolean singledemo;             // quit after playing a demo from cmdline

boolean precache = true;        // if true, load all graphics at start

// TODO: Heretic uses 16-bit shorts for consistency?
byte consistancy[MAXPLAYERS][BACKUPTICS];
char *savegamedir;

boolean testcontrols = false;
int testcontrols_mousespeed;


//
// controls (have defaults)
//



#define MAXPLMOVE       0x32

fixed_t forwardmove[2] = { 0x19, 0x32 };
fixed_t sidemove[2] = { 0x18, 0x28 };
fixed_t angleturn[3] = { 640, 1280, 320 };      // + slow turn

static int *weapon_keys[] =
{
    &key_weapon1,
    &key_weapon2,
    &key_weapon3,
    &key_weapon4,
    &key_weapon5,
    &key_weapon6,
    &key_weapon7
};

// Set to -1 or +1 to switch to the previous or next weapon.

static int next_weapon = 0;

// Used for prev/next weapon keys.

static const struct
{
    weapontype_t weapon;
    weapontype_t weapon_num;
} weapon_order_table[] = {
    { wp_staff,       wp_staff },
    { wp_gauntlets,   wp_staff },
    { wp_goldwand,    wp_goldwand },
    { wp_crossbow,    wp_crossbow },
    { wp_blaster,     wp_blaster },
    { wp_skullrod,    wp_skullrod },
    { wp_phoenixrod,  wp_phoenixrod },
    { wp_mace,        wp_mace },
    { wp_beak,        wp_beak },
};

#define SLOWTURNTICS    6

#define NUMKEYS 256
boolean gamekeydown[NUMKEYS];
int turnheld;                   // for accelerative turning
int lookheld;


boolean mousearray[MAX_MOUSE_BUTTONS + 1];
boolean *mousebuttons = &mousearray[1];
        // allow [-1]
int mousex, mousey;             // mouse values are used once
int dclicktime, dclickstate, dclicks;
int dclicktime2, dclickstate2, dclicks2;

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

#define MAX_JOY_BUTTONS 20

int joyxmove, joyymove;         // joystick values are repeated
int joystrafemove;
int joylook;
boolean joyarray[MAX_JOY_BUTTONS + 1];
boolean *joybuttons = &joyarray[1];     // allow [-1]

int savegameslot;
char savedescription[32];

static ticcmd_t basecmd; // [crispy]

int vanilla_demo_limit = 1;

int inventoryTics;

// haleyjd: removed WATCOMC

//=============================================================================
// Not used - ripped out for Heretic
/*
int G_CmdChecksum(ticcmd_t *cmd)
{
	int     i;
	int sum;

	sum = 0;
	for(i = 0; i < sizeof(*cmd)/4-1; i++)
	{
		sum += ((int *)cmd)[i];
	}
	return(sum);
}
*/

#ifdef __LIBRETRO__
// [AYCDoom] of any player (local multiplayer: G_BuildLocalTiccmd)
static boolean WeaponSelectableFor(const player_t *player, weapontype_t weapon)
{
    if (weapon == wp_beak)
    {
        return false;
    }

    return player->weaponowned[weapon];
}

#define WeaponSelectable(weapon) WeaponSelectableFor(player, weapon)
#define G_NextWeapon(direction) G_NextWeaponFor(&players[consoleplayer], direction)

static int G_NextWeaponFor(const player_t *player, int direction)
{
    weapontype_t weapon;
    int start_i, i;

    // Find index in the table.

    if (player->pendingweapon == wp_nochange)
    {
        weapon = player->readyweapon;
    }
    else
    {
        weapon = player->pendingweapon;
    }
#else
static boolean WeaponSelectable(weapontype_t weapon)
{
    if (weapon == wp_beak)
    {
        return false;
    }

    return players[consoleplayer].weaponowned[weapon];
}

static int G_NextWeapon(int direction)
{
    weapontype_t weapon;
    int start_i, i;

    // Find index in the table.

    if (players[consoleplayer].pendingweapon == wp_nochange)
    {
        weapon = players[consoleplayer].readyweapon;
    }
    else
    {
        weapon = players[consoleplayer].pendingweapon;
    }
#endif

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
    } while (i != start_i && !WeaponSelectable(weapon_order_table[i].weapon));

    return weapon_order_table[i].weapon_num;
}

boolean usearti = true;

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
    if (lowres_turn && abs(angle + prevcarry.angle) < 128)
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

/*
====================
=
= G_BuildTiccmd
=
= Builds a ticcmd from all of the available inputs or reads it from the
= demo buffer.
= If recording a demo, write it out
====================
*/


#ifdef __LIBRETRO__
// [AYCDoom] The gamepad's Shift (L2, lr_input.c) gives D-pad up and down
// and L3 the fly buttons: they fly up, down and back to the floor while the
// player flies; otherwise D-pad up and down look up and down, as the look
// keys do (L3 centers the view, as flying back to the floor does).
static boolean PadLooks(int playernum)
{
    return players[playernum].powers[pw_flight] == 0;
}

// [AYCDoom] Without mouse look, the view centers again once the player has
// walked for about two seconds since looking up or down (with the look
// keys, the gamepad's Shift + D-pad, the right stick): look is the look of
// the ticcmd, moving whether it moves the player, mouselook whether the
// player has mouse look (Permanent Mouse Look: for the local players after
// player 1 too, who look with their right stick).
#define LOOKSPRING_TICS (2 * TICRATE)

static int LookSpring(int playernum, int look, boolean moving,
                      boolean mouselook)
{
    static int walktics[MAXPLAYERS];
    int *const tics = &walktics[playernum];

    if (mouselook || look != 0 || demoplayback
     || players[playernum].lookdir == 0 || players[playernum].centering)
    {
        *tics = 0;
    }
    else if (moving)
    {
        *tics += ticdup;

        if (*tics >= LOOKSPRING_TICS)
        {
            *tics = 0;
            return TOCENTER;
        }
    }

    return look;
}
#endif

void G_BuildTiccmd(ticcmd_t *cmd, int maketic)
{
    int i;
    boolean strafe, bstrafe;
    int speed, tspeed, lspeed;
    int angle = 0; // [crispy]
    short mousex_angleturn; // [crispy]
    int forward, side;
    int look, arti;
    int flyheight;
    boolean turnleft, turnright; // [AYCDoom]
#ifdef __LIBRETRO__
    boolean padlookup, padlookdown;
    int quickstep;
#endif

    static unsigned int mbmlookctrl = 0; // [crispy]
    static unsigned int kbdlookctrl = 0; // [crispy]

    // haleyjd: removed externdriver crap

    // [crispy] For fast polling.
    G_PrepTiccmd();
    memcpy(cmd, &basecmd, sizeof(*cmd));
    memset(&basecmd, 0, sizeof(ticcmd_t));

    //cmd->consistancy =
    //      consistancy[consoleplayer][(maketic*ticdup)%BACKUPTICS];
    cmd->consistancy = consistancy[consoleplayer][maketic % BACKUPTICS];

//printf ("cons: %i\n",cmd->consistancy);

    strafe = gamekeydown[key_strafe] || mousebuttons[mousebstrafe]
        || joybuttons[joybstrafe];

    // [crispy] when "always run" is active,
    // pressing the "run" key will result in walking
    speed = (key_speed >= NUMKEYS
         || joybspeed >= MAX_JOY_BUTTONS);
    speed ^= speedkeydown();

    // haleyjd: removed externdriver crap
    
    forward = side = look = arti = flyheight = 0;

    // [AYCDoom] the turn keys (the D-pad too, lr_input.c), which a quick
    // turn under way leaves out
    turnleft = gamekeydown[key_left] || mousebuttons[mousebturnleft];
    turnright = gamekeydown[key_right] || mousebuttons[mousebturnright];

#ifdef __LIBRETRO__
    // [AYCDoom] a quick turn under way: no other key or stick turning
    quickstep = LR_QuickTurnStep(consoleplayer);

    if (quickstep)
    {
        angle += quickstep;
        turnleft = turnright = false;
        joyxmove = 0;
    }
#endif

//
// use two stage accelerative turning on the keyboard and joystick
//
    if (joyxmove < 0 || joyxmove > 0 || turnright || turnleft)
        turnheld += ticdup;
    else
        turnheld = 0;
    if (turnheld < SLOWTURNTICS)
        tspeed = 2;             // slow turn
    else
        tspeed = speed;

#ifdef __LIBRETRO__
    padlookup = PadLooks(consoleplayer) && joybuttons[joybflyup];
    padlookdown = PadLooks(consoleplayer) && joybuttons[joybflydown];
#endif
    if (gamekeydown[key_lookdown] || gamekeydown[key_lookup]
#ifdef __LIBRETRO__
     || padlookup || padlookdown
#endif
       )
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

        P_SetMessage(&players[consoleplayer], (joybspeed >= MAX_JOY_BUTTONS) ?
                     "ALWAYS RUN ON" :
                     "ALWAYS RUN OFF", false);

        S_StartSound(NULL, sfx_switch);

        gamekeydown[key_toggleautorun] = false;
    }

    // [crispy] Toggle vertical mouse movement
    if (gamekeydown[key_togglenovert])
    {
        novert = !novert;

        P_SetMessage(&players[consoleplayer], novert ?
                     "VERTICAL MOUSE MOVEMENT OFF" :
                     "VERTICAL MOUSE MOVEMENT ON", false);

        S_StartSound(NULL, sfx_switch);

        gamekeydown[key_togglenovert] = false;
    }

//
// let movement keys cancel each other out
//
    if (strafe)
    {
        if (!cmd->angleturn)
        {
            if (turnright)
                side += sidemove[speed];
            if (turnleft)
                side -= sidemove[speed];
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
        if (turnright)
            angle -= angleturn[tspeed];
        if (turnleft)
            angle += angleturn[tspeed];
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
        forward += forwardmove[speed];
    if (gamekeydown[key_down] || gamekeydown[key_alt_down]) // [crispy] add key_alt_*
        forward -= forwardmove[speed];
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
    if (gamekeydown[key_straferight] || gamekeydown[key_alt_straferight] || mousebuttons[mousebstraferight] // [crispy] add key_alt_*
     || joybuttons[joybstraferight])
        side += sidemove[speed];
    if (gamekeydown[key_strafeleft] || gamekeydown[key_alt_strafeleft] || mousebuttons[mousebstrafeleft] // [crispy] add key_alt_*
     || joybuttons[joybstrafeleft])
        side -= sidemove[speed];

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
    // Look up/down/center keys
    // [crispy] Keyboard lookspring
    if (crispy->freelook_hh == FREELOOK_HH_SPRING)
    {
        if (gamekeydown[key_lookup] || padlookup)
        {
            look = lspeed;
            kbdlookctrl += ticdup;
        }
        else if (gamekeydown[key_lookdown] || padlookdown)
        {
            look = -lspeed;
            kbdlookctrl += ticdup;
        }
        else if (use_analog && joylook)
        {
            joylook = joylook * joystick_look_sensitivity / 10;
            joylook = BETWEEN(-FRACUNIT, FRACUNIT, joylook);
            look = -FixedMul(2, joylook);
            kbdlookctrl += ticdup;
        }
        else if (joystick_look_sensitivity && joylook)
        {
            if (joylook < 0)
            {
                look = lspeed;
                kbdlookctrl += ticdup;
            }

            if (joylook > 0)
            {
                look = -lspeed;
                kbdlookctrl += ticdup;
            }
        }
        else if (gamekeydown[key_lookcenter] || kbdlookctrl)
        {
            look = TOCENTER;
            kbdlookctrl = 0;
        }
    }
    else
    {
        if (gamekeydown[key_lookup] || padlookup)
        {
            look = lspeed;
        }
        if (gamekeydown[key_lookdown] || padlookdown)
        {
            look = -lspeed;
        }
        if (use_analog && joylook)
        {
            joylook = joylook * joystick_look_sensitivity / 10;
            joylook = BETWEEN(-FRACUNIT, FRACUNIT, joylook);
            look = -FixedMul(2, joylook);
        }
        else if (joystick_look_sensitivity)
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
        // haleyjd: removed externdriver crap
        if (gamekeydown[key_lookcenter])
        {
            look = TOCENTER;
        }
    }

    // haleyjd: removed externdriver crap
    
    // Fly up/down/drop keys
    if (gamekeydown[key_flyup] || (joybuttons[joybflyup]
#ifdef __LIBRETRO__
                                  && !PadLooks(consoleplayer)
#endif
                                 ))
    {
        flyheight = 5;          // note that the actual flyheight will be twice this
    }
    if (gamekeydown[key_flydown] || (joybuttons[joybflydown]
#ifdef __LIBRETRO__
                                  && !PadLooks(consoleplayer)
#endif
                                 ))
    {
        flyheight = -5;
    }
    if (gamekeydown[key_flycenter] || joybuttons[joybflycenter])
    {
        flyheight = TOCENTER;
        // haleyjd: removed externdriver crap
        look = TOCENTER;
    }

    // Use artifact key
    if (gamekeydown[key_useartifact] || mousebuttons[mousebuseartifact]
        || joybuttons[joybuseartifact])
    {
        if (gamekeydown[key_speed] && !noartiskip)
        {
            if (players[consoleplayer].inventory[inv_ptr].type != arti_none)
            {
                gamekeydown[key_useartifact] = false;
                mousebuttons[mousebuseartifact] = false;
                cmd->arti = 0xff;       // skip artifact code
            }
        }
        else
        {
            if (inventory)
            {
                players[consoleplayer].readyArtifact =
                    players[consoleplayer].inventory[inv_ptr].type;
                inventory = false;
                cmd->arti = 0;
                usearti = false;
            }
            else if (usearti)
            {
                cmd->arti = players[consoleplayer].inventory[inv_ptr].type;
                usearti = false;
            }
        }
    }
    if (gamekeydown[key_arti_tome] && !cmd->arti
        && !players[consoleplayer].powers[pw_weaponlevel2])
    {
        gamekeydown[key_arti_tome] = false;
        cmd->arti = arti_tomeofpower;
    }
    else if (gamekeydown[key_arti_quartz] && !cmd->arti
        && (players[consoleplayer].mo->health < MAXHEALTH))
    {
        gamekeydown[key_arti_quartz] = false;
        cmd->arti = arti_health;
    }
    else if (gamekeydown[key_arti_urn] && !cmd->arti)
    {
        gamekeydown[key_arti_urn] = false;
        cmd->arti = arti_superhealth;
    }
    else if (gamekeydown[key_arti_bomb] && !cmd->arti)
    {
        gamekeydown[key_arti_bomb] = false;
        cmd->arti = arti_firebomb;
    }
    else if (gamekeydown[key_arti_ring] && !cmd->arti)
    {
        gamekeydown[key_arti_ring] = false;
        cmd->arti = arti_invulnerability;
    }
    else if (gamekeydown[key_arti_chaosdevice] && !cmd->arti)
    {
        gamekeydown[key_arti_chaosdevice] = false;
        cmd->arti = arti_teleport;
    }
    else if (gamekeydown[key_arti_shadowsphere] && !cmd->arti)
    {
        gamekeydown[key_arti_shadowsphere] = false;
        cmd->arti = arti_invisibility;
    }
    else if (gamekeydown[key_arti_wings] && !cmd->arti)
    {
        gamekeydown[key_arti_wings] = false;
        cmd->arti = arti_fly;
    }
    else if (gamekeydown[key_arti_torch] && !cmd->arti)
    {
        gamekeydown[key_arti_torch] = false;
        cmd->arti = arti_torch;
    }
    else if (gamekeydown[key_arti_morph] && !cmd->arti)
    {
        gamekeydown[key_arti_morph] = false;
        cmd->arti = arti_egg;
    }

//
// buttons
//
    cmd->chatchar = CT_dequeueChatChar();

    if (gamekeydown[key_fire] || mousebuttons[mousebfire]
        || joybuttons[joybfire])
        cmd->buttons |= BT_ATTACK;

    if (gamekeydown[key_use] || joybuttons[joybuse] || mousebuttons[mousebuse])
    {
        cmd->buttons |= BT_USE;
        dclicks = 0;            // clear double clicks if hit use button
    }

    // If the previous or next weapon button is pressed, the
    // next_weapon variable is set to change weapons when
    // we generate a ticcmd.  Choose a new weapon.
    // (Can't weapon cycle when the player is a chicken)

    if (gamestate == GS_LEVEL
     && players[consoleplayer].chickenTics == 0 && next_weapon != 0)
    {
        i = G_NextWeapon(next_weapon);
        cmd->buttons |= BT_CHANGE;
        cmd->buttons |= i << BT_WEAPONSHIFT;
    }
    else
    {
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

//
// mouse
//
    if (mousebuttons[mousebforward])
    {
        forward += forwardmove[speed];
    }

    if (mousebuttons[mousebbackward])
    {
	forward -= forwardmove[speed];
    }

    // Double click to use can be disabled 
   
    if (dclick_use)
    {
	//
	// forward double click
	//
	if (mousebuttons[mousebforward] != dclickstate && dclicktime > 1)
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

	//
	// strafe double click
	//

	bstrafe = mousebuttons[mousebstrafe] || joybuttons[joybstrafe];
	if (bstrafe != dclickstate2 && dclicktime2 > 1)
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

    if (strafe && !cmd->angleturn)
    {
        side += CarryMouseSide(CalcMouseSide(mousex));
    }

    // No mouse movement in previous frame?

    mousex_angleturn = cmd->angleturn;

    if (mousex_angleturn == 0)
    {
        testcontrols_mousespeed = 0;
    }

    if (angle)
    {
        cmd->angleturn = CarryAngle(cmd->angleturn + angle);
        localview.ticangleturn = cmd->angleturn - mousex_angleturn;
    }

    if (cmd->lookdir)
    {
        if (demorecording || lowres_turn)
        {
            // [Dasperal] Skip mouse look if it is TOCENTER cmd
            if (look != TOCENTER)
            {
                // [crispy] Map mouse movement to look variable when recording
                look += cmd->lookdir / MLOOKUNITLOWRES;

                // [crispy] Limit to max speed of keyboard look up/down
                if (look > 2)
                    look = 2;
                else if (look < -2)
                    look = -2;
            }
            cmd->lookdir = 0;
        }
        else
        {
            // [Dasperal] Allow precise vertical look with near 0 mouse movement
            if (cmd->lookdir > 0)
                cmd->lookdir = (cmd->lookdir + MLOOKUNIT - 1) / MLOOKUNIT;
            else
                cmd->lookdir = (cmd->lookdir - MLOOKUNIT + 1) / MLOOKUNIT;
        }
    }
    else if (!novert)
    {
        forward += CarryMouseVert(CalcMouseVert(mousey));
    }

    // [crispy] single click on mouse look button centers view
    if (mousebuttons[mousebmouselook]) // [crispy] clicked
    {
        mbmlookctrl += ticdup;
    }
    else if (mbmlookctrl) // [crispy] released
    {
        if (crispy->freelook_hh == FREELOOK_HH_SPRING ||
                mbmlookctrl < SLOWTURNTICS) // [crispy] short click
        {
            look = TOCENTER;
        }
        mbmlookctrl = 0;
    }

    mousex = mousey = 0;

#ifdef __LIBRETRO__
    // [AYCDoom] Always Run on SR50, in a tic that does not turn
    side = LR_SR50Side(side, sidemove[1], MAXPLMOVE, speed,
                       cmd->angleturn != 0);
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

#ifdef __LIBRETRO__
    if (cmd->lookdir == 0)
    {
        look = LookSpring(consoleplayer, look,
                          cmd->forwardmove != 0 || cmd->sidemove != 0,
                          crispy->mouselook);
    }
    else
    {
        LookSpring(consoleplayer, TOCENTER, false, crispy->mouselook);
    }
#endif

    if (players[consoleplayer].playerstate == PST_LIVE)
    {
        if (look < 0)
        {
            look += 16;
        }
        cmd->lookfly = look;
    }
    if (flyheight < 0)
    {
        flyheight += 16;
    }
    cmd->lookfly |= flyheight << 4;

//
// special buttons
//
    // [crispy] suppress pause when a new game is started
    if (sendpause && gameaction != ga_newgame)
    {
        sendpause = false;
        cmd->buttons = BT_SPECIAL | BTS_PAUSE;
    }

    if (sendsave)
    {
        sendsave = false;
        cmd->buttons =
            BT_SPECIAL | BTS_SAVEGAME | (savegameslot << BTS_SAVESHIFT);
    }

    if (lowres_turn)
    {
        if (shortticfix)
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

            prevcarry.angle += desired_angleturn - cmd->angleturn;
        }
        else
        {
            // truncate angleturn to the nearest 256 boundary
            // for recording demos with single byte values for turn
            cmd->angleturn &= 0xff00;
        }
    }
}


#ifdef __LIBRETRO__
//
// [AYCDoom] Local multiplayer (lr_split.h)
//

int local_players = 1;
int local_gamemode = 0;
int localplayers = 1;

// The game that starts next keeps the players of the game in progress
// (restarting the level, the next level, the warp cheat), unless it is
// started from the main menu (G_DeferedInitNewGame).
static boolean newgame_keepplayers;

// The inventory bar of each local player after player 1: open, and the
// tics it stays open (as inventory and inventoryTics are player 1's).
static boolean local_inventory[MAXPLAYERS];
static int local_inventorytics[MAXPLAYERS];

boolean G_InventoryOpen(int playernum)
{
    if (playernum == consoleplayer)
    {
        return inventory;
    }

    return playernum >= 0 && playernum < MAXPLAYERS
        && local_inventory[playernum];
}

// The inventory cursor of a local player after player 1 moves (direction
// -1: left, 1: right), as InventoryMoveLeft() and InventoryMoveRight()
// move player 1's: the first press opens the bar.
static void LocalInventoryMove(int playernum, int direction)
{
    player_t *const plr = &players[playernum];

    local_inventorytics[playernum] = 5 * 35;

    if (!local_inventory[playernum])
    {
        local_inventory[playernum] = true;
        return;
    }

    INV_PLAYER_BEGIN(plr);

    if (direction < 0)
    {
        inv_ptr--;
        if (inv_ptr < 0)
        {
            inv_ptr = 0;
        }
        else
        {
            curpos--;
            if (curpos < 0)
            {
                curpos = 0;
            }
        }
    }
    else
    {
        inv_ptr++;
        if (inv_ptr >= plr->inventorySlotNum)
        {
            inv_ptr--;
            if (inv_ptr < 0)
            {
                inv_ptr = 0;
            }
        }
        else
        {
            curpos++;
            if (curpos > CURPOS_MAX)
            {
                curpos = CURPOS_MAX;
            }
        }
    }

    INV_PLAYER_END();
}

// The inventory bars of the local players after player 1 close after a
// while, as player 1's does (G_Ticker).
static void LocalInventoryTicker(void)
{
    int i;

    for (i = 1; i < localplayers && i < MAXPLAYERS; i++)
    {
        if (local_inventory[i] && !(--local_inventorytics[i]))
        {
            player_t *const plr = &players[i];

            INV_PLAYER_BEGIN(plr);
            plr->readyArtifact = plr->inventory[inv_ptr].type;
            INV_PLAYER_END();
            local_inventory[i] = false;
        }
    }
}

//
// [AYCDoom] G_BuildLocalTiccmd
// The ticcmd of a local player after player 1, from the gamepad of its
// port: what G_BuildTiccmd() does with player 1's gamepad (analog moving,
// turning and looking, always run, weapon cycling, the inventory, flying).
//
void G_BuildLocalTiccmd(ticcmd_t *cmd, int maketic, int playernum)
{
    static boolean autorun[MAXLOCALPLAYERS];
    static boolean autorun_set[MAXLOCALPLAYERS];
    static unsigned int lookctrl[MAXLOCALPLAYERS];
    static int turnheld_local[MAXLOCALPLAYERS];
    static int lookheld_local[MAXLOCALPLAYERS];
    player_t *player;
    localpad_t *pad;
    unsigned int pressed;
    boolean turnleft, turnright, lookup, lookdown, strafe;
    int speed, tspeed, lspeed;
    int angle = 0;
    int forward = 0;
    int side = 0;
    int look = 0;
    int flyheight = 0;
    int quickstep;
    fixed_t value;

    memset(cmd, 0, sizeof(*cmd));

    if (playernum <= 0 || playernum >= MAXLOCALPLAYERS)
    {
        return;
    }

    player = &players[playernum];
    pad = &localpads[playernum];
    pressed = pad->pressed;
    pad->pressed = 0;

    // Not playing (single player, demos): an empty ticcmd.
    if (playernum >= localplayers || !playeringame[playernum])
    {
        autorun_set[playernum] = false;
        local_inventory[playernum] = false;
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
        P_SetMessage(player, autorun[playernum] ? "ALWAYS RUN ON"
                                                : "ALWAYS RUN OFF", false);
        S_StartSound(NULL, sfx_switch);
    }

    if ((pressed & LP_AUTOMAP) && gamestate == GS_LEVEL && !MenuActive)
    {
        D_SplitToggleAutomap(playernum);
    }

    // Show Last Message (R3).
    strafe = (pad->held & LP_STRAFE) != 0;
    speed = autorun[playernum];
    turnleft = (pad->held & LP_TURNLEFT) != 0;
    turnright = (pad->held & LP_TURNRIGHT) != 0;

    // Shift + D-pad up and down: flying up and down while the player
    // flies, else looking up and down (PadLooks).
    lookup = PadLooks(playernum) && (pad->held & LP_FLYUP);
    lookdown = PadLooks(playernum) && (pad->held & LP_FLYDOWN);

    // A quick turn under way: no other D-pad or stick turning.
    quickstep = LR_QuickTurnStep(playernum);

    if (quickstep)
    {
        angle += quickstep;
        turnleft = turnright = false;
        pad->turn = 0;
    }

    // The D-pad turns as player 1's turn keys do: slowly at first.
    if (turnleft || turnright)
    {
        turnheld_local[playernum] += ticdup;
    }
    else
    {
        turnheld_local[playernum] = 0;
    }

    tspeed = (turnheld_local[playernum] < SLOWTURNTICS) ? 2 : speed;

    if (lookup || lookdown)
    {
        lookheld_local[playernum] += ticdup;
    }
    else
    {
        lookheld_local[playernum] = 0;
    }

    lspeed = (lookheld_local[playernum] < SLOWTURNTICS) ? 1 : 2;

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
            angle -= angleturn[tspeed];
        }

        if (turnleft)
        {
            angle += angleturn[tspeed];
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

    // Looking up and down (Shift + D-pad, the right stick), centering the
    // view; with Free Look on Spring, the view centers when they are let go.
    value = pad->look;

    if (lookup)
    {
        look = lspeed;
    }
    else if (lookdown)
    {
        look = -lspeed;
    }
    else if (value && joystick_look_sensitivity)
    {
        value = value * joystick_look_sensitivity / 10;
        value = BETWEEN(-FRACUNIT, FRACUNIT, value);
        look = -FixedMul(2, value);
    }

    if (crispy->freelook_hh == FREELOOK_HH_SPRING)
    {
        if (look)
        {
            lookctrl[playernum] += ticdup;
        }
        else if (lookctrl[playernum])
        {
            look = TOCENTER;
            lookctrl[playernum] = 0;
        }
    }

    // Flying up and down, back to the floor (Shift + L3, which centers the
    // view too).
    if (!PadLooks(playernum))
    {
        if (pad->held & LP_FLYUP)
        {
            flyheight = 5;
        }

        if (pad->held & LP_FLYDOWN)
        {
            flyheight = -5;
        }
    }

    if (pad->held & LP_FLYCENTER)
    {
        flyheight = TOCENTER;
        look = TOCENTER;
    }

    // The inventory: Shift + D-pad left and right move through it, Shift
    // + R2 uses the item (or chooses it, with the bar open).
    if (pressed & LP_INVLEFT)
    {
        LocalInventoryMove(playernum, -1);
    }

    if (pressed & LP_INVRIGHT)
    {
        LocalInventoryMove(playernum, 1);
    }

    if (pressed & LP_USEARTIFACT)
    {
        INV_PLAYER_BEGIN(player);

        if (local_inventory[playernum])
        {
            player->readyArtifact = player->inventory[inv_ptr].type;
            local_inventory[playernum] = false;
            cmd->arti = 0;
        }
        else
        {
            cmd->arti = player->inventory[inv_ptr].type;
        }

        INV_PLAYER_END();
    }

    if (pad->held & LP_FIRE)
    {
        cmd->buttons |= BT_ATTACK;
    }

    if (pad->held & LP_USE)
    {
        cmd->buttons |= BT_USE;
    }

    // Weapon cycling (not as a chicken); with the player's automap open,
    // the same buttons zoom it out and in while held.
    if (D_SplitAutomapOpen(playernum))
    {
        AM_SplitZoom(playernum, (pad->held & LP_NEXTWEAPON) ? 1
                              : (pad->held & LP_PREVWEAPON) ? -1 : 0);
    }
    else if (gamestate == GS_LEVEL && player->mo != NULL
          && player->chickenTics == 0
          && (pressed & (LP_PREVWEAPON | LP_NEXTWEAPON)))
    {
        const int direction = (pressed & LP_NEXTWEAPON) ? 1 : -1;

        cmd->buttons |= BT_CHANGE;
        cmd->buttons |= G_NextWeaponFor(player, direction) << BT_WEAPONSHIFT;
    }

    // Always Run on SR50, in a tic that does not turn.
    side = LR_SR50Side(side, sidemove[1], MAXPLMOVE, speed,
                       angle != 0);

    forward = BETWEEN(-MAXPLMOVE, MAXPLMOVE, forward);
    side = BETWEEN(-MAXPLMOVE, MAXPLMOVE, side);

    cmd->forwardmove += forward;
    cmd->sidemove += side;
    cmd->angleturn = angle;

    // Without mouse look, the view centers again after a walk.
    look = LookSpring(playernum, look, forward != 0 || side != 0,
                      crispy->mouselook);

    // The look and fly deltas, in the lower and upper 4 bits of lookfly.
    if (player->playerstate == PST_LIVE)
    {
        if (look < 0)
        {
            look += 16;
        }
        cmd->lookfly = look;
    }

    if (flyheight < 0)
    {
        flyheight += 16;
    }

    cmd->lookfly |= flyheight << 4;

    if (lowres_turn)
    {
        cmd->angleturn = shortticfix ? (cmd->angleturn + 128) & 0xff00
                                     : cmd->angleturn & 0xff00;
    }
}

//
// [AYCDoom] G_SetLocalPlayers
// The players of a new game: one, or a local multiplayer game with the
// given game mode (the deathmatch value).
//
static void G_PrintLocalPlayers(void)
{
    if (LOCALGAME)
    {
        printf("Local game: %d players, %s\n", localplayers,
               deathmatch ? "deathmatch" : "co-operative");
    }
}

static void G_ClearLocalPlayers(void)
{
    memset(local_inventory, 0, sizeof(local_inventory));
    memset(inv_ptrs, 0, sizeof(inv_ptrs));
    memset(curposes, 0, sizeof(curposes));
}

void G_SetLocalPlayers(int numplayers, int gamemode)
{
    int i;

    localplayers = BETWEEN(1, MAXLOCALPLAYERS, numplayers);
    netgame = LOCALGAME;
    deathmatch = netgame ? BETWEEN(0, 1, gamemode) : 0;

    for (i = 0; i < MAXPLAYERS; i++)
    {
        playeringame[i] = i < localplayers;
    }

    consoleplayer = displayplayer = 0;
    G_ClearLocalPlayers();
    G_PrintLocalPlayers();
}

// The players of a loaded game: those of the savegame.
static void G_SetLocalPlayersFromSave(void)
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
    G_ClearLocalPlayers();
    G_PrintLocalPlayers();
}

// A new game started from the main menu: single player, and Setup's
// Local players and Game mode go back to 1 and Co-operative.
void G_DeferedInitNewGame(skill_t skill, int episode, int map)
{
    G_DeferedInitNew(skill, episode, map);
    newgame_keepplayers = false;
    local_players = 1;
    local_gamemode = 0;
}
#endif

/*
==============
=
= G_DoLoadLevel
=
==============
*/

void G_DoLoadLevel(void)
{
    int i;

#ifdef __LIBRETRO__
    LR_ClearQuickTurns(); // [AYCDoom] no quick turn under way

    // [AYCDoom] Failsafe: the next level of a demo that plays (its first
    // one: G_DoPlayDemo) spawns its things with no Vanilla-Breaking
    // settings ("critical"): the check of the demo reel (G_Ticker) turns
    // them on for its level changes, and fast monsters would take it out
    // of sync.
    if (demoplayback)
    {
        CheckCrispySingleplayer(false);
    }
#endif

    levelstarttic = gametic;    // for time calculation
    gamestate = GS_LEVEL;
    for (i = 0; i < MAXPLAYERS; i++)
    {
        if (playeringame[i] && players[i].playerstate == PST_DEAD)
            players[i].playerstate = PST_REBORN;
        memset(players[i].frags, 0, sizeof(players[i].frags));
    }

    // [crispy] wand start
    if (crispy->pistolstart)
    {
        if (crispy->singleplayer)
        {
#ifdef __LIBRETRO__
            // [AYCDoom] each player of a local multiplayer game
            for (i = 0; i < localplayers; i++)
            {
                G_PlayerReborn(i);
            }
#else
            G_PlayerReborn(0);
#endif
        }
        else if (demoplayback && !singledemo)
        {
            // no-op - silently ignore pistolstart when playing demo from
            // the demo reel
        }
        else
        {
            const char message[] = "The -wandstart option is not supported"
                                   " for demos and\n"
                                   " network play.";
            I_Error(message);
        }
    }

    P_SetupLevel(gameepisode, gamemap, 0, gameskill);
    displayplayer = consoleplayer;      // view the guy you are playing
    gameaction = ga_nothing;
#ifdef __LIBRETRO__
    D_SplitStart(); // [AYCDoom] the palettes of the local players
#endif
    Z_CheckHeap();

//
// clear cmd building stuff
//

    memset(gamekeydown, 0, sizeof(gamekeydown));
    joyxmove = joyymove = joystrafemove = joylook = 0;
    mousex = mousey = 0;
    memset(&localview, 0, sizeof(localview)); // [crispy]
    memset(&carry, 0, sizeof(carry)); // [crispy]
    memset(&prevcarry, 0, sizeof(prevcarry)); // [crispy]
    memset(&basecmd, 0, sizeof(basecmd)); // [crispy]
    sendpause = sendsave = paused = false;
    memset(mousearray, 0, sizeof(mousearray));
    memset(joyarray, 0, sizeof(joyarray));

    if (testcontrols)
    {
        P_SetMessage(&players[consoleplayer], "PRESS ESCAPE TO QUIT.", false);
    }
}

static void SetJoyButtons(unsigned int buttons_mask)
{
    int i;
    player_t* plr;

    plr = &players[consoleplayer];

    for (i=0; i<MAX_JOY_BUTTONS; ++i)
    {
        int button_on = (buttons_mask & (1 << i)) != 0;

        // Detect button press:

        if (!joybuttons[i] && button_on)
        {
            // Weapon cycling:

            if (i == joybprevweapon)
            {
                next_weapon = -1;
            }
            else if (i == joybnextweapon)
            {
                next_weapon = 1;
            }
            else if (i == joybinvleft)
            {
                InventoryMoveLeft();
            }
            else if (i == joybinvright)
            {
                InventoryMoveRight();
            }
            else if (i == joybuseartifact)
            {
                if (!inventory)
                {
                    plr->readyArtifact = plr->inventory[inv_ptr].type;
                }
                usearti = true;
            }
        }

        joybuttons[i] = button_on;
    }
}

// If an InventoryMove*() function is called when the inventory is not active,
// it will instead activate the inventory without attempting to change the
// selected item. This action is indicated by a return value of false.
// Otherwise, it attempts to change items and will return a value of true.

static boolean InventoryMoveLeft()
{
    inventoryTics = 5 * 35;

    if (MenuActive)
    {
        return false;
    }
    if (!inventory)
    {
        inventory = true;
        return false;
    }
    inv_ptr--;
    if (inv_ptr < 0)
    {
        inv_ptr = 0;
    }
    else
    {
        curpos--;
        if (curpos < 0)
        {
            curpos = 0;
        }
    }
    return true;
}

static boolean InventoryMoveRight()
{
    player_t *plr;

    plr = &players[consoleplayer];
    inventoryTics = 5 * 35;

    if (MenuActive)
    {
        return false;
    }
    if (!inventory)
    {
        inventory = true;
        return false;
    }
    inv_ptr++;
    if (inv_ptr >= plr->inventorySlotNum)
    {
        inv_ptr--;
        if (inv_ptr < 0)
            inv_ptr = 0;
    }
    else
    {
        curpos++;
        if (curpos > CURPOS_MAX)
        {
            curpos = CURPOS_MAX;
        }
    }
    return true;
}

static void SetMouseButtons(unsigned int buttons_mask)
{
    int i;
    player_t *plr;

    plr = &players[consoleplayer];

    for (i=0; i<MAX_MOUSE_BUTTONS; ++i)
    {
        unsigned int button_on = (buttons_mask & (1 << i)) != 0;

        // Detect button press:

        if (!mousebuttons[i] && button_on)
        {
            if (i == mousebprevweapon)
            {
                next_weapon = -1;
            }
            else if (i == mousebnextweapon)
            {
                next_weapon = 1;
            }
            else if (i == mousebinvleft)
            {
                InventoryMoveLeft();
            }
            else if (i == mousebinvright)
            {
                InventoryMoveRight();
            }
            else if (i == mousebuseartifact)
            {
                if (!inventory)
                {
                    plr->readyArtifact = plr->inventory[inv_ptr].type;
                }
                usearti = true;
            }
        }

        mousebuttons[i] = button_on;
    }
}

/*
===============================================================================
=
= G_Responder
=
= get info needed to make ticcmd_ts for the players
=
===============================================================================
*/

boolean G_Responder(event_t * ev)
{
    player_t *plr;

    plr = &players[consoleplayer];
    if (ev->type == ev_keyup && ev->data1 == key_useartifact)
    {                           // flag to denote that it's okay to use an artifact
        if (!inventory)
        {
            plr->readyArtifact = plr->inventory[inv_ptr].type;
        }
        usearti = true;
    }

    // [crispy] demo fast-forward
    if (ev->type == ev_keydown && ev->data1 == key_demospeed && 
        (demoplayback || gamestate == GS_DEMOSCREEN))
    {
        singletics = !singletics;
        return true;
    }

    // Check for spy mode player cycle
    if (gamestate == GS_LEVEL && ev->type == ev_keydown
        && ev->data1 == KEY_F12 && !deathmatch)
    {                           // Cycle the display player
        do
        {
            displayplayer++;
            if (displayplayer == MAXPLAYERS)
            {
                displayplayer = 0;
            }
        }
        while (!playeringame[displayplayer]
               && displayplayer != consoleplayer);
        return (true);
    }

    if (gamestate == GS_LEVEL)
    {
        if (CT_Responder(ev))
        {                       // Chat ate the event
            return (true);
        }
        if (SB_Responder(ev))
        {                       // Status bar ate the event
            return (true);
        }
        if (AM_Responder(ev))
        {                       // Automap ate the event
            return (true);
        }
    }

    if (ev->type == ev_mouse)
    {
        testcontrols_mousespeed = abs(ev->data2);
    }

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
            if (ev->data1 == key_invleft)
            {
                if (InventoryMoveLeft())
                {
                    return (true);
                }
                break;
            }
            if (ev->data1 == key_invright)
            {
                if (InventoryMoveRight())
                {
                    return (true);
                }
                break;
            }
            if (ev->data1 == key_pause && !MenuActive)
            {
                sendpause = true;
                return (true);
            }
#ifdef __LIBRETRO__
            // [AYCDoom] quick turn taps (the D-pad too, lr_input.c)
            if (ev->data1 < NUMKEYS && !gamekeydown[ev->data1]
             && (ev->data1 == key_left || ev->data1 == key_right))
            {
                LR_TurnTap(consoleplayer, ev->data1 == key_left ? 1 : -1,
                           gamekeydown[key_strafe] || mousebuttons[mousebstrafe]
                           || (joybstrafe >= 0 && joybuttons[joybstrafe]));
            }
#endif
            if (ev->data1 < NUMKEYS)
            {
                gamekeydown[ev->data1] = true;
            }
            return (true);      // eat key down events

        case ev_keyup:
            if (ev->data1 < NUMKEYS)
            {
                gamekeydown[ev->data1] = false;
            }
            return (false);     // always let key up events filter down

        case ev_mouse:
            SetMouseButtons(ev->data1);
            mousex += ev->data2;
            mousey += ev->data3;
            return (true);      // eat events

        case ev_joystick:
#ifdef __LIBRETRO__
            // [AYCDoom] the turning stick pushed sideways twice: a quick turn
            // (it strafes with Strafe On held)
            {
                static int stickside;
                const unsigned int b = (unsigned int) ev->data1;

                LR_StickTurnTap(consoleplayer, &stickside, ev->data2,
                                gamekeydown[key_strafe]
                                || mousebuttons[mousebstrafe]
                                || (joybstrafe >= 0
                                    && (b & (1u << joybstrafe))));
            }
#endif
            SetJoyButtons(ev->data1);
            joyxmove = ev->data2;
            joyymove = ev->data3;
            joystrafemove = ev->data4;
            joylook = ev->data5;
            return (true);      // eat events

        default:
            break;
    }
    return (false);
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
        localview.angle = basecmd.angleturn << 16;
        mousex = 0;
    }

    if (mousey && (crispy->mouselook || mousebuttons[mousebmouselook]))
    {
        const double vert = CalcMouseVert(mousey);
        basecmd.lookdir += mouse_y_invert ?
                            CarryPitch(-vert): CarryPitch(vert);
        mousey = 0;
    }
}

// [crispy] take a screenshot after rendering the next frame
static void G_CrispyScreenShot()
{
    // [crispy] increase screenshot filename limit
    V_ScreenShot("HTIC%04i.%s");
    if (gamestate == GS_LEVEL)
        P_SetMessage(&players[consoleplayer], DEH_String("SCREEN SHOT"), false);
    if (crispy->screenshot == 2)
    {
        R_SetViewSize(BETWEEN(3, 11, screenblocks), detailLevel);
    }
    crispy->screenshot = 0;
}


/*
===============================================================================
=
= G_Ticker
=
===============================================================================
*/

#ifdef __LIBRETRO__
// [AYCDoom] A demo records as vanilla Heretic would record it, whatever
// the core options say (G_LibretroRecordDemo): should anything come back
// on that vanilla Heretic would not play back the same, it goes off again
// and a toast says so. (The Vanilla-Breaking settings, "critical", are
// off while it records: G_Ticker.)
static void G_CheckVanillaRecording(void)
{
    if (level_timelimit)
    {
        level_timelimit = 0;
        LR_DemoNotVanilla(demoname, "a level time limit came on (off again)");
    }

    if (fraglimit)
    {
        fraglimit = 0;
        LR_DemoNotVanilla(demoname, "a frag limit came on (off again)");
    }

    if (longtics)
    {
        LR_DemoNotVanilla(demoname, "the longtics demo format");
    }
    else if (!lowres_turn)
    {
        lowres_turn = true;
        LR_DemoNotVanilla(demoname, "shorttic turning went off (on again)");
    }
}

boolean G_LibretroDemoEnded(void)
{
    return demo_to_setup;
}

void G_LibretroClearDemoEnd(void)
{
    demo_to_setup = false;
}

// [AYCDoom] A new or loaded game ends the playback of a demo file of
// Setup's (the menu allows both): its memory goes, and the end of the
// game no longer brings setup back.
static void G_LeaveDemoPlayback(void)
{
    if (!demoplayback)
    {
        return;
    }

    if (demo_is_file && demo_file_buffer != NULL)
    {
        Z_Free(demo_file_buffer);
    }

    demo_file_buffer = NULL;
    demo_is_file = false;
    singledemo = false;
}
#endif

void G_Ticker(void)
{
    int i, buf;
    ticcmd_t *cmd = NULL;
    extern boolean automapactive;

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

//
// do player reborns if needed
//
    for (i = 0; i < MAXPLAYERS; i++)
        if (playeringame[i] && players[i].playerstate == PST_REBORN)
            G_DoReborn(i);
#ifdef __LIBRETRO__
        // [AYCDoom] and players waiting for room to spawn, in the same turn
        else if (playeringame[i] && gamestate == GS_LEVEL && !paused
              && LR_PlayerWaiting(&players[i]))
            LR_WaitingPlayerSpawns(i);
#endif

//
// do things to change the game state
//
    while (gameaction != ga_nothing)
    {
        // [crispy] check if we are in the demo reel
#ifdef __LIBRETRO__
        // [AYCDoom] a local multiplayer game has no network to keep in sync
        CheckCrispySingleplayer(!demorecording && gameaction != ga_playdemo && (!netgame || LOCALGAME));
#else
        CheckCrispySingleplayer(!demorecording && gameaction != ga_playdemo && !netgame);
#endif
        switch (gameaction)
        {
            case ga_loadlevel:
                G_DoLoadLevel();
                break;
            case ga_newgame:
                G_DoNewGame();
                break;
            case ga_loadgame:
                G_DoLoadGame();
                break;
            case ga_savegame:
                G_DoSaveGame();
                break;
            case ga_playdemo:
                G_DoPlayDemo();
                break;
            case ga_screenshot:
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
                BorderNeedRefresh = true;
                gameaction = ga_nothing;
                break;
            case ga_completed:
                G_DoCompleted();
                break;
            case ga_worlddone:
                G_DoWorldDone();
                break;
            case ga_victory:
                F_StartFinale();
                break;
            default:
                break;
        }
    }


#ifdef __LIBRETRO__
    // [AYCDoom] Failsafe: whichever way the demo started, the
    // Vanilla-Breaking settings ("critical") never act while it plays or
    // records.
    if ((demoplayback || demorecording) && crispy->singleplayer)
    {
        CheckCrispySingleplayer(false);
    }
#endif

//
// get commands, check consistancy, and build new consistancy check
//
    //buf = gametic%BACKUPTICS;
    buf = (gametic / ticdup) % BACKUPTICS;

    for (i = 0; i < MAXPLAYERS; i++)
        if (playeringame[i])
        {
            cmd = &players[i].cmd;

            memcpy(cmd, &netcmds[i], sizeof(ticcmd_t));

            if (demoplayback)
                G_ReadDemoTiccmd(cmd);
            if (demorecording)
                G_WriteDemoTiccmd(cmd);

            if (netgame && !netdemo && !(gametic % ticdup))
            {
                if (gametic > BACKUPTICS
#ifdef __LIBRETRO__
                    && !LOCALGAME
#endif
                    && consistancy[i][buf] != cmd->consistancy)
                {
                    I_Error("consistency failure (%i should be %i)",
                            cmd->consistancy, consistancy[i][buf]);
                }
                if (players[i].mo)
                    consistancy[i][buf] = players[i].mo->x;
                else
                    consistancy[i][buf] = rndindex;
            }
        }

//
// check for special buttons
//
    for (i = 0; i < MAXPLAYERS; i++)
        if (playeringame[i])
        {
            if (players[i].cmd.buttons & BT_SPECIAL)
            {
                switch (players[i].cmd.buttons & BT_SPECIALMASK)
                {
                    case BTS_PAUSE:
                        paused ^= 1;
                        if (paused)
                        {
                            S_PauseSound();
                        }
                        else
                        {
                            S_ResumeSound();
                        }
                        break;

                    case BTS_SAVEGAME:
                        if (!savedescription[0])
                        {
                            if (netgame)
                            {
                                M_StringCopy(savedescription,
                                             DEH_String("NET GAME"),
                                             sizeof(savedescription));
                            }
                            else
                            {
                                M_StringCopy(savedescription,
                                             DEH_String("SAVE GAME"),
                                             sizeof(savedescription));
                            }
                        }
                        savegameslot =
                            (players[i].cmd.
                             buttons & BTS_SAVEMASK) >> BTS_SAVESHIFT;
                        gameaction = ga_savegame;
                        break;
                }
            }
        }
    // turn inventory off after a certain amount of time
    if (inventory && !(--inventoryTics))
    {
        players[consoleplayer].readyArtifact =
            players[consoleplayer].inventory[inv_ptr].type;
        inventory = false;
        cmd->arti = 0;
    }
#ifdef __LIBRETRO__
    // [AYCDoom] and those of the other local players
    if (gamestate == GS_LEVEL && !paused)
    {
        LocalInventoryTicker();
    }
#endif

    oldleveltime = leveltime; // [crispy] Track if game is running

//
// do main actions
//
//
// do main actions
//
    switch (gamestate)
    {
        case GS_LEVEL:
            P_Ticker();
            SB_Ticker();
            AM_Ticker();
            CT_Ticker();
#ifdef __LIBRETRO__
            D_SplitTicker(); // [AYCDoom] the palettes of the local players
#endif
            break;
        case GS_INTERMISSION:
            IN_Ticker();
            break;
        case GS_FINALE:
            F_Ticker();
            break;
        case GS_DEMOSCREEN:
            D_PageTicker();
            break;
    }
}


/*
==============================================================================

						PLAYER STRUCTURE FUNCTIONS

also see P_SpawnPlayer in P_Things
==============================================================================
*/

/*
====================
=
= G_InitPlayer
=
= Called at the start
= Called by the game initialization functions
====================
*/

void G_InitPlayer(int player)
{
    // clear everything else to defaults
    G_PlayerReborn(player);
}


/*
====================
=
= G_PlayerFinishLevel
=
= Can when a player completes a level
====================
*/

void G_PlayerFinishLevel(int player)
{
    player_t *p;
    int i;

/*      // BIG HACK
	inv_ptr = 0;
	curpos = 0;
*/
    // END HACK
    p = &players[player];
    for (i = 0; i < p->inventorySlotNum; i++)
    {
        p->inventory[i].count = 1;
    }
    p->artifactCount = p->inventorySlotNum;

    if (!deathmatch)
    {
        for (i = 0; i < 16; i++)
        {
            P_PlayerUseArtifact(p, arti_fly);
        }
    }
    memset(p->powers, 0, sizeof(p->powers));
    memset(p->keys, 0, sizeof(p->keys));
    playerkeys = 0;
//      memset(p->inventory, 0, sizeof(p->inventory));
    if (p->chickenTics)
    {
        p->readyweapon = p->mo->special1.i;       // Restore weapon
        p->chickenTics = 0;
    }
    p->messageTics = 0;
    p->centerMessageTics = 0;
    p->lookdir = p->oldlookdir = 0;
    p->mo->flags &= ~MF_SHADOW; // Remove invisibility
    p->extralight = 0;          // Remove weapon flashes
    p->fixedcolormap = 0;       // Remove torch
    p->damagecount = 0;         // No palette changes
    p->bonuscount = 0;
    p->rain1 = NULL;
    p->rain2 = NULL;
    if (p == &players[consoleplayer])
    {
        SB_state = -1;          // refresh the status bar
    }
}

/*
====================
=
= G_PlayerReborn
=
= Called after a player dies
= almost everything is cleared and initialized
====================
*/

#ifdef __LIBRETRO__
// [AYCDoom] Core options Multiplayer > Keep Keys on Death, Keep Weapons on
// Death: local games alone, never in a demo (one that plays has a single
// local player).
boolean keep_keys_on_death, keep_weapons_on_death;

// The co-op player respawning (G_DoReborn), who keeps what those say.
static int reborn_keeper = -1;
#endif

void G_PlayerReborn(int player)
{
    player_t *p;
    int i;
    int frags[MAXPLAYERS];
    int killcount, itemcount, secretcount;
    boolean secret;
#ifdef __LIBRETRO__
    const boolean keeper = player == reborn_keeper && LOCALGAME
                        && !demorecording && !demoplayback && !deathmatch;
    boolean keys[NUMKEYS];
    boolean weapons[NUMWEAPONS];

    reborn_keeper = -1;
    memcpy(keys, players[player].keys, sizeof(keys));
    memcpy(weapons, players[player].weaponowned, sizeof(weapons));
#endif

    secret = false;
    memcpy(frags, players[player].frags, sizeof(frags));
    killcount = players[player].killcount;
    itemcount = players[player].itemcount;
    secretcount = players[player].secretcount;

    p = &players[player];
    if (p->didsecret)
    {
        secret = true;
    }
    memset(p, 0, sizeof(*p));

    memcpy(players[player].frags, frags, sizeof(players[player].frags));
    players[player].killcount = killcount;
    players[player].itemcount = itemcount;
    players[player].secretcount = secretcount;

    p->usedown = p->attackdown = true;  // don't do anything immediately
    p->playerstate = PST_LIVE;
    p->health = MAXHEALTH;
    p->readyweapon = p->pendingweapon = wp_goldwand;
    p->weaponowned[wp_staff] = true;
    p->weaponowned[wp_goldwand] = true;
    p->messageTics = 0;
    p->lookdir = 0;
    p->ammo[am_goldwand] = 50;
    for (i = 0; i < NUMAMMO; i++)
    {
        p->maxammo[i] = maxammo[i];
    }
    if (gamemap == 9 || secret)
    {
        p->didsecret = true;
    }
#ifdef __LIBRETRO__
    // [AYCDoom] Keep Keys/Weapons on Death: a co-op player keeps their keys
    // and weapons (not their ammo), the Elven Wand in hand
    if (keeper && keep_keys_on_death)
    {
        memcpy(p->keys, keys, sizeof(keys));
    }
    if (keeper && keep_weapons_on_death)
    {
        memcpy(p->weaponowned, weapons, sizeof(weapons));
        p->weaponowned[wp_beak] = false;
    }
#endif
    if (p == &players[consoleplayer])
    {
        SB_state = -1;          // refresh the status bar
        inv_ptr = 0;            // reset the inventory pointer
        curpos = 0;
    }
#ifdef __LIBRETRO__
    // [AYCDoom] the inventory cursor of a local player
    else if (IS_SPLIT_PLAYER(p))
    {
        INV_PLAYER_BEGIN(p);
        inv_ptr = 0;
        curpos = 0;
        INV_PLAYER_END();
        local_inventory[player] = false;
    }
#endif
}

/*
====================
=
= G_CheckSpot
=
= Returns false if the player cannot be respawned at the given mapthing_t spot
= because something is occupying it
====================
*/

void P_SpawnPlayer(mapthing_t * mthing);

boolean G_CheckSpot(int playernum, mapthing_t * mthing)
{
    fixed_t x, y;
    subsector_t *ss;
    unsigned an;
    mobj_t *mo;

    x = mthing->x << FRACBITS;
    y = mthing->y << FRACBITS;

    players[playernum].mo->flags2 &= ~MF2_PASSMOBJ;
    if (!P_CheckPosition(players[playernum].mo, x, y))
    {
        players[playernum].mo->flags2 |= MF2_PASSMOBJ;
        return false;
    }
    players[playernum].mo->flags2 |= MF2_PASSMOBJ;

// spawn a teleport fog
    ss = R_PointInSubsector(x, y);
    an = ((unsigned) ANG45 * (mthing->angle / 45)) >> ANGLETOFINESHIFT;

    mo = P_SpawnMobj(x + 20 * finecosine[an], y + 20 * finesine[an],
                     ss->sector->floorheight + TELEFOGHEIGHT, MT_TFOG);

    if (players[consoleplayer].viewz != 1)
        S_StartSound(mo, sfx_telept);   // don't start sound on first frame

    return true;
}

/*
====================
=
= G_DeathMatchSpawnPlayer
=
= Spawns a player at one of the random death match spots
= called at level load and each death
====================
*/

void G_DeathMatchSpawnPlayer(int playernum)
{
    int i, j;
    int selections;

    selections = deathmatch_p - deathmatchstarts;
#ifdef __LIBRETRO__
    // [AYCDoom] local games: maps with fewer than four deathmatch starts
    // too (the player starts with them), and a player without a free
    // start in 20 tries takes the first free one in turn from the start of
    // its turn, else waits there for room (LR_DeathMatchSpawnPlayer); while
    // a demo records, only where vanilla Heretic stops with an error (so
    // the demo of one plays back)
    if ((LOCALGAME && (!G_DemoRecording() || selections < 4))
     || (netdemo && selections < 4))
    {
        if (selections < 4)
        {
            G_NotVanillaInDemo("fewer than four deathmatch starts (vanilla "
                               "Heretic stops with an error)");
        }

        LR_DeathMatchSpawnPlayer(playernum);
        return;
    }
#endif
    if (selections < 4)
        I_Error("Only %i deathmatch spots, 4 required", selections);

    for (j = 0; j < 20; j++)
    {
        i = P_Random() % selections;
        if (G_CheckSpot(playernum, &deathmatchstarts[i]))
        {
            deathmatchstarts[i].type = playernum + 1;
            P_SpawnPlayer(&deathmatchstarts[i]);
            return;
        }
    }

// no good spot, so the player will probably get stuck
    P_SpawnPlayer(&playerstarts[playernum]);
}

/*
====================
=
= G_DoReborn
=
====================
*/

void G_DoReborn(int playernum)
{
#ifndef __LIBRETRO__
    int i;
#endif

    // quit demo unless -demoextend
    if (!demoextend && G_CheckDemoStatus())
        return;
    if (!netgame)
        gameaction = ga_loadlevel;      // reload the level from scratch
    else
    {                           // respawn at the start
        players[playernum].mo->player = NULL;   // dissasociate the corpse

        // spawn at random spot if in death match
        if (deathmatch)
        {
            G_DeathMatchSpawnPlayer(playernum);
            return;
        }

#ifdef __LIBRETRO__
        // [AYCDoom] Keep Keys/Weapons on Death (G_PlayerReborn, which each
        // spawn below calls)
        reborn_keeper = playernum;

        // [AYCDoom] the starts (those of this level's players: vanilla's
        // four, or the local game's), then (local games) next to another
        // player or a deathmatch start, else waiting at its start for room
        // (LR_CoopRebornPlayer)
        if (LR_CoopRebornPlayer(playernum))
        {
            return;
        }
#else
        if (G_CheckSpot(playernum, &playerstarts[playernum]))
        {
            P_SpawnPlayer(&playerstarts[playernum]);
            return;
        }
        // try to spawn at one of the other players spots
        for (i = 0; i < MAXPLAYERS; i++)
            if (G_CheckSpot(playernum, &playerstarts[i]))
            {
                playerstarts[i].type = playernum + 1;   // fake as other player
                P_SpawnPlayer(&playerstarts[i]);
                playerstarts[i].type = i + 1;   // restore
                return;
            }
#endif
        // he's going to be inside something.  Too bad.
        P_SpawnPlayer(&playerstarts[playernum]);
    }
}


void G_ScreenShot(void)
{
    gameaction = ga_screenshot;
}


/*
====================
=
= G_DoCompleted
=
====================
*/

boolean secretexit;

void G_ExitLevel(void)
{
    secretexit = false;
    gameaction = ga_completed;
}

void G_SecretExitLevel(void)
{
    secretexit = true;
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
    static FILE *fstream = NULL;

    int i, playerKills = 0, playerItems = 0, playerSecrets = 0;

    char levelTimeString[TIMESTRSIZE];
    char totalTimeString[TIMESTRSIZE];
    char *decimal;

    if (fstream == NULL)
    {
        fstream = fopen("levelstat.txt", "w");

        if (fstream == NULL)
        {
            fprintf(stderr, "G_WriteLevelStat: Unable to open levelstat.txt for writing!\n");
            return;
        }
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

    fprintf(fstream, "E%dM%d%s - %s (%s)  K: %d/%d  I: %d/%d  S: %d/%d\n",
            gameepisode, gamemap, (secretexit ? "s" : ""),
            levelTimeString, totalTimeString, playerKills, totalkills, 
            playerItems, totalitems, playerSecrets, totalsecret);
}

void G_DoCompleted(void)
{
    int i;
    static int afterSecret[5] = { 7, 5, 5, 5, 4 };

    // [crispy] Write level statistics upon exit
    if (M_ParmExists("-levelstat"))
    {
        G_WriteLevelStat();
    }

    gameaction = ga_nothing;

    // quit demo unless -demoextend
    if (!demoextend && G_CheckDemoStatus())
    {
        return;
    }
    for (i = 0; i < MAXPLAYERS; i++)
    {
        if (playeringame[i])
        {
            G_PlayerFinishLevel(i);
        }
    }
    prevmap = gamemap;
    if (secretexit == true)
    {
        gamemap = 9;
    }
    else if (gamemap == 9)
    {                           // Finished secret level
        gamemap = afterSecret[gameepisode - 1];
    }
    else if (gamemap == 8)
    {
        // [crispy] track intermission at end of episode
        finalintermission = true;
    }
    else
    {
        gamemap++;
    }

    // [crispy] total time for all completed levels (only count seconds)
    totalleveltimes += (leveltime - leveltime % TICRATE);

    gamestate = GS_INTERMISSION;
    IN_Start();
}

//============================================================================
//
// G_WorldDone
//
//============================================================================

void G_WorldDone(void)
{
    gameaction = ga_worlddone;

    // [crispy] track intermission at end of episode
    if (finalintermission)
    {
        gameaction = ga_victory;
    }
}

//============================================================================
//
// G_DoWorldDone
//
//============================================================================

void G_DoWorldDone(void)
{
    gamestate = GS_LEVEL;
    G_DoLoadLevel();
    gameaction = ga_nothing;
    viewactive = true;
}

//---------------------------------------------------------------------------
//
// PROC G_LoadGame
//
// Can be called by the startup code or the menu task.
//
//---------------------------------------------------------------------------

static char *savename = NULL;

void G_LoadGame(char *name)
{
    savename = M_StringDuplicate(name);
    gameaction = ga_loadgame;
}

//---------------------------------------------------------------------------
//
// PROC G_DoLoadGame
//
// Called by G_Ticker based on gameaction.
//
//---------------------------------------------------------------------------

#define VERSIONSIZE 16

void G_DoLoadGame(void)
{
    int i;
    int a, b, c;
    char savestr[SAVESTRINGSIZE];
    char vcheck[VERSIONSIZE], readversion[VERSIONSIZE];
    const player_t *p; // [crispy]

    p = &players[consoleplayer]; // [crispy]

    gameaction = ga_nothing;
#ifdef __LIBRETRO__
    G_LeaveDemoPlayback();
#endif

    SV_OpenRead(savename);

    free(savename);
    savename = NULL;

    // Skip the description field
    SV_Read(savestr, SAVESTRINGSIZE);

    memset(vcheck, 0, sizeof(vcheck));
    DEH_snprintf(vcheck, VERSIONSIZE, "version %i", HERETIC_VERSION);
    SV_Read(readversion, VERSIONSIZE);

#ifdef __LIBRETRO__
    sv_playerslots = VANILLA_MAXPLAYERS;

    if (strncmp(readversion, vcheck, VERSIONSIZE) != 0)
    {
        // [AYCDoom] a savegame of players 5 to 16
        memset(vcheck, 0, sizeof(vcheck));
        M_snprintf(vcheck, VERSIONSIZE, SV_XP_VERSION, HERETIC_VERSION,
                   MAXPLAYERS);

        if (strncmp(readversion, vcheck, VERSIONSIZE) != 0)
        {                       // Bad version
            SV_Close();
            return;
        }

        sv_playerslots = MAXPLAYERS;
    }
#else
    if (strncmp(readversion, vcheck, VERSIONSIZE) != 0)
    {                           // Bad version
        return;
    }
#endif
    gameskill = SV_ReadByte();
    gameepisode = SV_ReadByte();
    gamemap = SV_ReadByte();
    for (i = 0; i < MAXPLAYERS; i++)
    {
#ifdef __LIBRETRO__
        playeringame[i] = i < sv_playerslots ? SV_ReadByte() : false;
#else
        playeringame[i] = SV_ReadByte();
#endif
    }
#ifdef __LIBRETRO__
    // [AYCDoom] a local multiplayer game goes on with its players
    G_SetLocalPlayersFromSave();
#endif
    // Load a base level
    G_InitNew(gameskill, gameepisode, gamemap);

    // Create leveltime
    a = SV_ReadByte();
    b = SV_ReadByte();
    c = SV_ReadByte();
    leveltime = (a << 16) + (b << 8) + c;

    // De-archive all the modifications
    P_UnArchivePlayers();
    P_UnArchiveWorld();
    P_UnArchiveThinkers();
    P_UnArchiveSpecials();
    P_RestoreTargets();

    // [crispy] point to active artifact after load
#ifdef __LIBRETRO__
    // [AYCDoom] of each local player
    for (p = players; p < players + localplayers; p++)
    {
    INV_PLAYER_BEGIN(p);
#endif
    for (i = 0; i < p->inventorySlotNum; i++)
    {
        if (p->inventory[i].type == p->readyArtifact)
        {
            curpos = inv_ptr = i;
            curpos = (curpos > CURPOS_MAX) ? CURPOS_MAX : curpos;
            break;
        }
    }
#ifdef __LIBRETRO__
    INV_PLAYER_END();
    }
#endif

    if (SV_ReadByte() != SAVE_GAME_TERMINATOR)
    {                           // Missing savegame termination marker
        I_Error("Bad savegame");
    }

    // [crispy] read more extended savegame data
    P_ReadExtendedSaveGameData();

    SV_Close();
}

/*
====================
=
= G_InitNew
=
= Can be called by the startup code or the menu task
= consoleplayer, displayplayer, playeringame[] should be set
====================
*/

skill_t d_skill;
int d_episode;
int d_map;

void G_DeferedInitNew(skill_t skill, int episode, int map)
{
    d_skill = skill;
    d_episode = episode;
    d_map = map;
    gameaction = ga_newgame;
#ifdef __LIBRETRO__
    newgame_keepplayers = true;
#endif

    // [crispy] if a new game is started during demo recording, start a new demo
    if (demorecording)
    {
	G_CheckDemoStatus();
	Z_Free(demoname);
#ifdef __LIBRETRO__
	// [AYCDoom] a new demo file in the demos folder, of the same players
	G_RecordNewDemo(d_skill, d_episode, d_map);
#else
	G_RecordDemo(d_skill, 1, d_episode, d_map, orig_demoname);
#endif
    }
}

void G_DoNewGame(void)
{
#ifdef __LIBRETRO__
    G_LeaveDemoPlayback();

    // [AYCDoom] restarting the level, the next level and the warp cheat
    // keep the players of the game in progress; any other new game is
    // single player (a local multiplayer game starts from Setup's Level
    // Warp)
    if (!(newgame_keepplayers && usergame && !demoplayback))
    {
        G_SetLocalPlayers(1, 0);
        level_timelimit = 0;
        fraglimit = 0;
    }

    newgame_keepplayers = false;
#endif
    G_InitNew(d_skill, d_episode, d_map);
    gameaction = ga_nothing;
}

void G_InitNew(skill_t skill, int episode, int map)
{
    int i;
    int speed;
    // [crispy] Support for sky textures from H+H IWAD.
    static const char *skyLumpNames[2][5] = {
        { "SKY1", "SKY2", "SKY3", "SKY1", "SKY3" },
        { "SKY1", "SKY2", "SKY3", "SKY4", "SKY5" }
    };
    const boolean RemasterSky = (R_CheckTextureNumForName(DEH_String("SKY4")) != -1)
                             && (R_CheckTextureNumForName(DEH_String("SKY5")) != -1);
    const char *ep6Sky = DEH_String(RemasterSky ? "SKY6" : "SKY1");

    if (paused)
    {
        paused = false;
        S_ResumeSound();
    }
    if (skill < sk_baby)
        skill = sk_baby;
    if (skill > sk_nightmare)
        skill = sk_nightmare;
    if (episode < 1)
        episode = 1;
    // Up to 9 episodes for testing
    if (episode > 9)
        episode = 9;
    if (map < 1)
        map = 1;
    if (map > 9)
        map = 9;
    M_ClearRandom();
    if (respawnparm)
    {
        respawnmonsters = true;
    }
    else
    {
        respawnmonsters = false;
    }
    // Set monster missile speeds
    speed = skill == sk_nightmare || critical->fast;
    for (i = 0; MonsterMissileInfo[i].type != -1; i++)
    {
        mobjinfo[MonsterMissileInfo[i].type].speed
            = MonsterMissileInfo[i].speed[speed] << FRACBITS;
    }
    // Force players to be initialized upon first level load
    for (i = 0; i < MAXPLAYERS; i++)
    {
        players[i].playerstate = PST_REBORN;
        players[i].didsecret = false;
    }
    // Set up a bunch of globals
    usergame = true;            // will be set false if a demo
    paused = false;
    demorecording = false;
    demoplayback = false;
#ifdef __LIBRETRO__
    if (!demo_play_starting)
#endif
    netdemo = false;
    viewactive = true;
    gameepisode = episode;
    gamemap = map;
    gameskill = skill;
    BorderNeedRefresh = true;

    // [crispy] total time for all completed levels
    totalleveltimes = 0;

    // [crispy] track intermission at end of episode
    finalintermission = false;

    // Set the sky map
    if (episode > 5)
    {
        skytexture = R_TextureNumForName(ep6Sky);
    }
    else
    {
        skytexture = R_TextureNumForName(DEH_String(skyLumpNames[RemasterSky][episode - 1]));
    }

//
// give one null ticcmd_t
//
#if 0
    gametic = 0;
    maketic = 1;
    for (i = 0; i < MAXPLAYERS; i++)
        nettics[i] = 1;         // one null event for this gametic
    memset(localcmds, 0, sizeof(localcmds));
    memset(netcmds, 0, sizeof(netcmds));
#endif
    G_DoLoadLevel();
}


/*
===============================================================================

							DEMO RECORDING

===============================================================================
*/

#define DEMOMARKER      0x80
#define DEMOHEADER_RESPAWN    0x20
#define DEMOHEADER_LONGTICS   0x10
#define DEMOHEADER_NOMONSTERS 0x02

void G_ReadDemoTiccmd(ticcmd_t * cmd)
{
#ifdef __LIBRETRO__
    if ((demo_play_end != NULL
         && demo_play_end - demo_p < (longtics ? 7 : 6))
        || *demo_p == DEMOMARKER)
#else
    if (*demo_p == DEMOMARKER)
#endif
    {                           // end of demo data stream
        G_CheckDemoStatus();
        return;
    }
    cmd->forwardmove = ((signed char) *demo_p++);
    cmd->sidemove = ((signed char) *demo_p++);

    // If this is a longtics demo, read back in higher resolution

    if (longtics)
    {
        cmd->angleturn = *demo_p++;
        cmd->angleturn |= (*demo_p++) << 8;
    }
    else
    {
        cmd->angleturn = ((unsigned char) *demo_p++) << 8;
    }

    cmd->buttons = (unsigned char) *demo_p++;
    cmd->lookfly = (unsigned char) *demo_p++;
    cmd->arti = (unsigned char) *demo_p++;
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

void G_WriteDemoTiccmd(ticcmd_t * cmd)
{
    byte *demo_start;

    if (gamekeydown[key_demo_quit]) // press to end demo recording
#ifdef __LIBRETRO__
    {
        // [AYCDoom] the demo is saved, and the game goes on to setup
        gamekeydown[key_demo_quit] = false;
        G_CheckDemoStatus();
        return;
    }
#else
        G_CheckDemoStatus();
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
    *demo_p++ = cmd->lookfly;
    *demo_p++ = cmd->arti;

    // reset demo pointer back
    demo_p = demo_start;

#ifdef __LIBRETRO__
    // [AYCDoom] "Vanilla Demo Limit" core option: the demo ends when the
    // original's demo buffer (-maxdemo, 128 KiB) would be full
    if (vanilla_demo_limit && demo_p - demobuffer > demo_max_size - 16)
    {
        demo_limit_reached = true;
        G_CheckDemoStatus();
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
            G_CheckDemoStatus();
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

    G_ReadDemoTiccmd(cmd);      // make SURE it is exactly the same
}



/*
===================
=
= G_RecordDemo
=
===================
*/

void G_RecordDemo(skill_t skill, int numplayers, int episode, int map,
                  const char *name)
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

    //!
    // @category demo
    //
    // Record or playback a demo with high resolution turning.
    //

    longtics = D_NonVanillaRecord(M_ParmExists("-longtics"),
                                  "vvHeretic longtics demo");

    // If not recording a longtics demo, record in low res

    lowres_turn = !longtics;

    //!
    // @category demo
    //
    // Don't smooth out low resolution turning when recording a demo.
    //

    shortticfix = (!M_ParmExists("-noshortticfix"));
    //[crispy] make shortticfix the default

    G_InitNew(skill, episode, map);
    usergame = false;
    demoname_size = strlen(name) + 5 + 6; // [crispy] + 6 for "-00000"
    demoname = Z_Malloc(demoname_size, PU_STATIC, NULL);
    M_snprintf(demoname, demoname_size, "%s.lmp", name);
    maxsize = 0x20000;

    // [crispy] prevent overriding demos by adding a file name suffix
    for ( ; j <= 99999 && (fp = fopen(demoname, "rb")) != NULL; j++)
    {
	M_snprintf(demoname, demoname_size, "%s-%05d.lmp", name, j);
	fclose (fp);
    }

    //!
    // @arg <size>
    // @category demo
    // @vanilla
    //
    // Specify the demo buffer size (KiB)
    //

    i = M_CheckParmWithArgs("-maxdemo", 1);
    if (i)
        maxsize = atoi(myargv[i + 1]) * 1024;
    demobuffer = Z_Malloc(maxsize, PU_STATIC, NULL);
    demoend = demobuffer + maxsize;
#ifdef __LIBRETRO__
    demo_max_size = maxsize;
    demo_limit_reached = false;
#endif

    demo_p = demobuffer;
    *demo_p++ = skill;
    *demo_p++ = episode;
    *demo_p++ = map;

    // Write special parameter bits onto player one byte.
    // This aligns with vvHeretic demo usage:
    //   0x20 = -respawn
    //   0x10 = -longtics
    //   0x02 = -nomonsters

    *demo_p = 1; // assume player one exists
    if (D_NonVanillaRecord(respawnparm, "vvHeretic -respawn header flag"))
    {
        *demo_p |= DEMOHEADER_RESPAWN;
    }
    if (longtics)
    {
        *demo_p |= DEMOHEADER_LONGTICS;
    }
    if (D_NonVanillaRecord(nomonsters, "vvHeretic -nomonsters header flag"))
    {
        *demo_p |= DEMOHEADER_NOMONSTERS;
    }
    demo_p++;

#ifdef __LIBRETRO__
    // [AYCDoom] vanilla's four players (Setup's Record a demo has no more)
    for (i = 1; i < VANILLA_MAXPLAYERS; i++)
#else
    for (i = 1; i < MAXPLAYERS; i++)
#endif
        *demo_p++ = playeringame[i];

#ifdef __LIBRETRO__
    // [AYCDoom] (no end of a demo that played: the demo being recorded is
    // read back as it is written, G_ReadDemoTiccmd)
    demo_play_end = NULL;
#endif
    demorecording = true;
}

#ifdef __LIBRETRO__
// [AYCDoom] A new demo of a new game in the demos folder,
// [WAD]-[date_time]-[N]P.lmp, of the players set up, with a toast that
// names it.
static void G_RecordNewDemo(skill_t skill, int episode, int map)
{
    static char *basename = NULL;
    char *name = LR_NewDemoName(localplayers);

    free(basename);
    basename = name != NULL ? name : M_StringDuplicate("aycdoom-demo");
    orig_demoname = basename;

    // (its warnings from the start: G_RecordDemo loads its first level)
    LR_DemoWarningsReset();
    demo_record_starting = true;
    G_RecordDemo(skill, localplayers, episode, map, basename);
    demo_record_starting = false;

    // (in the header as vvHeretic has them: the original plays the demo
    // without them)
    if (respawnparm)
    {
        LR_DemoNotVanilla(demoname, "respawning monsters (vvHeretic's "
                                    "demo header flag)");
    }

    if (nomonsters)
    {
        LR_DemoNotVanilla(demoname, "no monsters (vvHeretic's demo header "
                                    "flag)");
    }

    LR_DemoRecordingToast(demoname);
}

// [AYCDoom] What the original would not play back the same, in the demo
// being recorded (or about to be, as it loads its first level): a
// "Not vanilla" toast.
boolean G_DemoRecording(void)
{
    return demorecording || demo_record_starting;
}

void G_NotVanillaInDemo(const char *what)
{
    if (demorecording || demo_record_starting)
    {
        LR_DemoNotVanilla(demorecording ? demoname : NULL, what);
    }
}

// [AYCDoom] Setup's "Record a demo": a new game, recorded as vanilla
// Heretic records it whatever the core options say: low resolution
// turning (G_RecordDemo), no time or frag limit, no fast monsters (the
// original has none), and the Vanilla-Breaking settings ("critical") and
// Keep Keys/Weapons on Death off while it records; G_CheckVanillaRecording()
// keeps an eye on it. A deathmatch is one only with -deathmatch, as the
// demo header does not say: the demo's footer has it (G_AddDemoFooter).
void G_LibretroRecordDemo(int skill, int episode, int map, int numplayers,
                          int gamemode)
{
    level_timelimit = 0;
    fraglimit = 0;
    crispy->fast = false;
    CheckCrispySingleplayer(false);
    G_SetLocalPlayers(BETWEEN(1, VANILLA_MAXPLAYERS, numplayers), gamemode);
    G_RecordNewDemo(skill, episode, map);
}
#endif


/*
===================
=
= G_PlayDemo
=
===================
*/

static const char *defdemoname;

void G_DeferedPlayDemo(const char *name)
{
    defdemoname = name;
    gameaction = ga_playdemo;

    // [crispy] fast-forward demo up to the desired map
    if (crispy->demowarp)
    {
        nodrawers = true;
        singletics = true;
    }
}

void G_DoPlayDemo(void)
{
    skill_t skill;
    int i, lumpnum, episode, map;

    gameaction = ga_nothing;
#ifdef __LIBRETRO__
    // [AYCDoom] The demo file of Setup's "Replay a demo" (lump number -1),
    // read whole (G_LibretroPlayDemo); one too short to hold its header is
    // not played, and the core goes back to setup.
    if (demo_file_buffer != NULL)
    {
        lumpnum = -1;
        demobuffer = demo_file_buffer;
        demo_play_end = demobuffer + demo_file_length;
        demo_is_file = true;

        if (demo_file_length < 3 + VANILLA_MAXPLAYERS)
        {
            LR_ShowMessage("This demo has nothing in it.", 300);
            demoplayback = true;
            G_CheckDemoStatus();
            return;
        }
    }
    else
    {
    // [AYCDoom] A demo lump that is missing, or too short to hold its
    // header (an empty one, 0 bytes), is not played: on to what follows
    // it. One that plays starts as it was recorded, with no fast monsters,
    // respawning monsters or missing monsters of the game that came before
    // it (Level Warp's, or -fast...: as DOOM's demos set their own, and
    // games after them have none), no Vanilla-Breaking settings
    // ("critical"), and the tic size its own header says (not that of a
    // longtics demo before it).
    lumpnum = W_CheckNumForName(defdemoname);
    if (lumpnum < 0 || W_LumpLength(lumpnum) < 3 + VANILLA_MAXPLAYERS)
    {
        D_AdvanceDemo();
        return;
    }
    demobuffer = W_CacheLumpNum(lumpnum, PU_STATIC);
    demo_play_end = demobuffer + W_LumpLength(lumpnum);
    }
    CheckCrispySingleplayer(false);
    crispy->fast = false;
    // [AYCDoom] no local multiplayer game: the demo's players (a network
    // game if it has more than one), no deathmatch (demos do not say)
    localplayers = 1;
    netgame = false;
    deathmatch = 0;
    respawnparm = false;
    nomonsters = false;
    longtics = false;
#else
    lumpnum = W_GetNumForName(defdemoname);
    demobuffer = W_CacheLumpNum(lumpnum, PU_STATIC);
#endif
    demo_p = demobuffer;
    skill = *demo_p++;
    episode = *demo_p++;
    map = *demo_p++;

    // vvHeretic allows extra options to be stored in the upper bits of
    // the player 1 present byte. However, this is a non-vanilla extension.
#ifdef __LIBRETRO__
    // [AYCDoom] (a demo file plays with them)
#define D_NonVanillaPlayback(c, l, f) \
    ((l) < 0 ? (c) : D_NonVanillaPlayback((c), (l), (f)))
#endif
    if (D_NonVanillaPlayback((*demo_p & DEMOHEADER_LONGTICS) != 0,
                             lumpnum, "vvHeretic longtics demo"))
    {
        longtics = true;
    }
    if (D_NonVanillaPlayback((*demo_p & DEMOHEADER_RESPAWN) != 0,
                             lumpnum, "vvHeretic -respawn header flag"))
    {
        respawnparm = true;
    }
    if (D_NonVanillaPlayback((*demo_p & DEMOHEADER_NOMONSTERS) != 0,
                             lumpnum, "vvHeretic -nomonsters header flag"))
    {
        nomonsters = true;
    }
#ifdef __LIBRETRO__
#undef D_NonVanillaPlayback
#endif

#ifdef __LIBRETRO__
    // [AYCDoom] vanilla's four players, no more
    for (i = 0; i < MAXPLAYERS; i++)
        playeringame[i] = i < VANILLA_MAXPLAYERS && (*demo_p++) != 0;
#else
    for (i = 0; i < MAXPLAYERS; i++)
        playeringame[i] = (*demo_p++) != 0;
#endif

    if (playeringame[1] || M_CheckParm("-solo-net") > 0
                        || M_CheckParm("-netdemo") > 0)
    {
    	netgame = true;
    }

#ifdef __LIBRETRO__
    // [AYCDoom] a demo file of a deathmatch: its footer's command line
    // says so (-deathmatch), past the end marker after the last tic
    if (lumpnum < 0 && netgame)
    {
        int numplayers = 0;
        const byte *p = demo_p;

        for (i = 0; i < MAXPLAYERS; i++)
        {
            numplayers += playeringame[i];
        }

        while (p < demo_play_end && *p != DEMOMARKER)
        {
            p += numplayers * (longtics ? 7 : 6);
        }

        if (p < demo_play_end)
        {
            deathmatch = LR_DemoFooterHasParm(p + 1, demo_play_end - p - 1,
                                              "-deathmatch");
        }
    }
#endif

    precache = false;           // don't spend a lot of time in loadlevel
#ifdef __LIBRETRO__
    // [AYCDoom] (as the level loads: the spawns of a demo of a local game)
    netdemo = netgame;
    demo_play_starting = true;
#endif
    G_InitNew(skill, episode, map);
#ifdef __LIBRETRO__
    demo_play_starting = false;
#endif
    precache = true;
    usergame = false;
    demoplayback = true;

    if (netgame == true)
    {
      netdemo = true;
    }
}

#ifdef __LIBRETRO__
// [AYCDoom] Setup's "Replay a demo": a demo file, after which the core
// goes back to setup (G_CheckDemoStatus).
void G_LibretroPlayDemo(const char *path)
{
    static char *name = NULL;
    int length;
    byte *data = LR_ReadDemoFile(path, &length);

    if (data == NULL)
    {
        char toast[256];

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
    demo_file_length = length;
    level_timelimit = 0;
    fraglimit = 0;
    singledemo = true;
    G_DoPlayDemo();
}

// [AYCDoom] The demo being recorded is saved (the content closes).
void G_LibretroSaveDemo(void)
{
    if (demorecording)
    {
        G_CheckDemoStatus();
    }
}
#endif


/*
===================
=
= G_TimeDemo
=
===================
*/

void G_TimeDemo(char *name)
{
    skill_t skill;
    int episode, map, i;

    demobuffer = demo_p = W_CacheLumpName(name, PU_STATIC);
#ifdef __LIBRETRO__
    demo_play_end = NULL;
#endif
    skill = *demo_p++;
    episode = *demo_p++;
    map = *demo_p++;

    // Read special parameter bits: see G_RecordDemo() for details.
    longtics = (*demo_p & DEMOHEADER_LONGTICS) != 0;

    // don't overwrite arguments from the command line
    respawnparm |= (*demo_p & DEMOHEADER_RESPAWN) != 0;
    nomonsters  |= (*demo_p & DEMOHEADER_NOMONSTERS) != 0;

    for (i = 0; i < MAXPLAYERS; i++)
    {
#ifdef __LIBRETRO__
        playeringame[i] = i < VANILLA_MAXPLAYERS && (*demo_p++) != 0;
#else
        playeringame[i] = (*demo_p++) != 0;
#endif
    }

    if (playeringame[1] || M_CheckParm("-solo-net") > 0
                        || M_CheckParm("-netdemo") > 0)
    {
      netgame = true;
    }

    G_InitNew(skill, episode, map);
    starttime = I_GetTime();

    usergame = false;
    demoplayback = true;
    timingdemo = true;
    singletics = true;

    if (netgame == true)
    {
      netdemo = true;
    }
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

    mem_fputs(" -complevel 0", stream);

#ifdef __LIBRETRO__
    // [AYCDoom] what the demo header does not say (or says only to ports
    // that read vvHeretic's header flags)
    if (deathmatch)
    {
        mem_fputs(" -deathmatch", stream);
    }

    if (respawnparm)
    {
        mem_fputs(" -respawn", stream);
    }

    if (nomonsters)
    {
        mem_fputs(" -nomonsters", stream);
    }
#endif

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
    char *project_string;

    MEMFILE *stream = mem_fopen_write();

    wadinfo_t header = { "PWAD" };
    header.numlumps = LONG(NUM_DEMO_FOOTER_LUMPS);
    mem_fwrite(&header, 1, sizeof(header), stream);

    project_string = M_StringReplace(PACKAGE_STRING, "Doom", "Heretic");

    mem_fputs(project_string, stream);
    mem_fputs(DEMO_FOOTER_SEPARATOR, stream);
    size = WriteCmdLineLump(stream);
    mem_fputs(DEMO_FOOTER_SEPARATOR, stream);

    header.infotableofs = LONG(mem_ftell(stream));
    mem_fseek(stream, 0, MEM_SEEK_SET);
    mem_fwrite(&header, 1, sizeof(header), stream);
    mem_fseek(stream, 0, MEM_SEEK_END);

    filepos = sizeof(wadinfo_t);
    filepos = WriteFileInfo("PORTNAME", strlen(project_string), filepos, stream);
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

    free(project_string);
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

boolean G_CheckDemoStatus(void)
{
    int endtime, realtics;

    if (timingdemo)
    {
        float fps;
        endtime = I_GetTime();
        realtics = endtime - starttime;
        fps = ((float) gametic * TICRATE) / realtics;
        I_Error("timed %i gametics in %i realtics (%f fps)",
                gametic, realtics, fps);
    }

    if (demoplayback)
    {
#ifdef __LIBRETRO__
        // [AYCDoom] a demo file of Setup's: its memory goes, and the core
        // goes back to setup
        if (demo_is_file)
        {
            if (demo_file_buffer != NULL)
            {
                Z_Free(demo_file_buffer);
                demo_file_buffer = NULL;
            }

            demo_is_file = false;
        }
        else
        {
            W_ReleaseLumpName(defdemoname);
        }

        demoplayback = false;
        netdemo = false;
        netgame = false;
        deathmatch = 0;

        if (singledemo)
        {
            singledemo = false;
            demo_to_setup = true;
            return true;
        }

        D_AdvanceDemo();
        return true;
#else
        if (singledemo)
            I_Quit();

        W_ReleaseLumpName(defdemoname);
        demoplayback = false;
        netdemo = false;
        netgame = false;
        D_AdvanceDemo();
        return true;
#endif
    }

    if (demorecording)
    {
#ifdef __LIBRETRO__
        boolean success;
#endif
        *demo_p++ = DEMOMARKER;
        G_AddDemoFooter();
#ifdef __LIBRETRO__
        success =
#endif
        M_WriteFile(demoname, demobuffer, demo_p - demobuffer);
        Z_Free(demobuffer);
        demorecording = false;
#ifdef __LIBRETRO__
        // [AYCDoom] a toast, and back to setup, unless a new game starts
        // a new demo; never an error that closes the game
        {
            char toast[256];

            M_snprintf(toast, sizeof(toast),
                       !success ? "The demo could not be saved: %s"
                       : demo_limit_reached ? "Demo saved (vanilla size "
                                              "limit reached): %s"
                       : "Demo saved: %s", M_BaseName(demoname));
            LR_ShowMessage(toast, 360);
            fprintf(stderr, "Demo %s %s\n", demoname,
                    success ? "recorded" : "could not be saved");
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
        I_Error("Demo %s recorded", demoname);
        }
        else
        {
            fprintf(stderr, "Demo %s recorded\n", demoname);
        }
#endif
    }

    return false;
}

/**************************************************************************/
/**************************************************************************/

//==========================================================================
//
// G_SaveGame
//
// Called by the menu task.  <description> is a 24 byte text string.
//
//==========================================================================

void G_SaveGame(int slot, char *description)
{
    savegameslot = slot;
    M_StringCopy(savedescription, description, sizeof(savedescription));
    sendsave = true;
}

//==========================================================================
//
// G_DoSaveGame
//
// Called by G_Ticker based on gameaction.
//
//==========================================================================

void G_DoSaveGame(void)
{
    int i;
    char *filename;
    char verString[VERSIONSIZE];
    char *description;

    filename = SV_Filename(savegameslot);

    description = savedescription;

    SV_Open(filename);
    SV_Write(description, SAVESTRINGSIZE);
    memset(verString, 0, sizeof(verString));
#ifdef __LIBRETRO__
    // [AYCDoom] a game of players 5 to 16 is no vanilla savegame
    sv_playerslots = NUMPLAYERSLOTS;
    if (sv_playerslots > VANILLA_MAXPLAYERS)
    {
        M_snprintf(verString, VERSIONSIZE, SV_XP_VERSION, HERETIC_VERSION,
                   sv_playerslots);
    }
    else
#endif
    DEH_snprintf(verString, VERSIONSIZE, "version %i", HERETIC_VERSION);
    SV_Write(verString, VERSIONSIZE);
    SV_WriteByte(gameskill);
    SV_WriteByte(gameepisode);
    SV_WriteByte(gamemap);
#ifdef __LIBRETRO__
    for (i = 0; i < sv_playerslots; i++)
#else
    for (i = 0; i < MAXPLAYERS; i++)
#endif
    {
        SV_WriteByte(playeringame[i]);
    }
    SV_WriteByte(leveltime >> 16);
    SV_WriteByte(leveltime >> 8);
    SV_WriteByte(leveltime);
    P_ArchivePlayers();
    P_ArchiveWorld();
    P_ArchiveThinkers();
    P_ArchiveSpecials();
    SV_WriteSaveGameEOF();
    // [crispy] write extended savegame data
    P_WriteExtendedSaveGameData();
    SV_Close();

    gameaction = ga_nothing;
    savedescription[0] = 0;
    P_SetMessage(&players[consoleplayer], DEH_String(TXT_GAMESAVED), true);

    free(filename);
}

