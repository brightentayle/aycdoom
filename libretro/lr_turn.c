//
// AYCDoom - libretro port of Crispy Doom
//
// DOOM's turning and strafing in Heretic, Hexen and Strife
// (src/doom/g_game.c): the quick turn ("Double-Tap for 180 Turn" and the
// Turn 180 button) and Always Run on SR50. Built into each of the three
// games with its own headers (LR_ENGINE_HERETIC, LR_ENGINE_HEXEN or
// LR_ENGINE_STRIFE).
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

#ifdef __LIBRETRO__

#include <string.h>

#if defined(LR_ENGINE_HEXEN)
#include "h2def.h"
#else
#include "doomdef.h"
#endif

#if defined(LR_ENGINE_STRIFE)
#include "doomstat.h"
#endif

#include "i_timer.h"
#include "m_fixed.h"
#include "m_misc.h"

#include "lr_split.h"

#if defined(LR_ENGINE_STRIFE)
#define MENU_OPEN menuactive
#else
#define MENU_OPEN MenuActive
#endif

// am_map.c: the automap is shown; player 1's follows the player.
extern boolean automapactive;
extern int followplayer;

// Quick turn ("Double-Tap for 180 Turn" core option): a turn key or D-pad
// direction pressed twice within quickturn_window ms ("Double-Tap
// Sensitivity") turns the player around that way, over QUICKTURN_TICS
// tics (8192 angle units a tic, whole steps of the original's demo
// turning, so demos record it exactly). The turning stick pushed sideways
// twice counts too, within the same time.
#define QUICKTURN_TICS     4

boolean quickturn_enabled = true;
int quickturn_window = 200;

// The turning stick past STICKTAP_THRESHOLD of its throw is pressed that
// way, and let go once back under it.
#define STICKTAP_THRESHOLD (FRACUNIT / 2)

static int quickturn[MAXPLAYERS];      // tics left: > 0 left, < 0 right
static int lasttap_dir[MAXPLAYERS];    // the last press: 1 left, -1 right
static int lasttap_time[MAXPLAYERS];

void LR_ClearQuickTurns(void)
{
    memset(quickturn, 0, sizeof(quickturn));
    memset(lasttap_dir, 0, sizeof(lasttap_dir));
}

// The D-pad and the arrows pan player 1's automap when it does not
// follow the player (the other players' automaps always follow theirs).
static boolean PadPansAutomap(int playernum)
{
    if (!automapactive || followplayer)
    {
        return false;
    }

    if (D_SplitActive())
    {
        return playernum == D_SplitFirstPlayer()
            && D_SplitAutomapOpen(playernum);
    }

    return playernum == consoleplayer;
}

void LR_TurnTap(int playernum, int dir, boolean strafing)
{
    const int now = I_GetTimeMS();

    if (playernum < 0 || playernum >= MAXPLAYERS)
    {
        return;
    }

    if (!quickturn_enabled
     || strafing || PadPansAutomap(playernum) || gamestate != GS_LEVEL
     || MENU_OPEN || demoplayback || players[playernum].mo == NULL)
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

void LR_StickTurnTap(int playernum, int *side, int turn, boolean strafing)
{
    const int dir = turn < -STICKTAP_THRESHOLD ? 1
                  : turn > STICKTAP_THRESHOLD ? -1 : 0;

    if (dir != *side)
    {
        *side = dir;

        if (dir != 0)
        {
            LR_TurnTap(playernum, dir, strafing);
        }
    }
}

void LR_Turn180(int playernum)
{
    if (playernum == 0)
    {
        playernum = consoleplayer;
    }

    if (playernum < 0 || playernum >= MAXPLAYERS
     || gamestate != GS_LEVEL || MENU_OPEN || demoplayback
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

int LR_QuickTurnStep(int playernum)
{
    const int step = (ANG180 >> FRACBITS) / QUICKTURN_TICS;

    if (playernum < 0 || playernum >= MAXPLAYERS)
    {
        return 0;
    }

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

// Always Run on SR50 ("Always Run" core option): running, the strafing
// of a tic that does not turn goes up to the game's top speed (maxmove)
// from its running sidemove (runside), as vanilla's Strafe On with a
// strafe key does (SR50). A tic that turns keeps the running sidemove:
// vanilla's Strafe On turns no key, mouse or joystick, so no vanilla
// control turns and strafes past runside in the same tic.
boolean always_run_sr50 = false;

int LR_SR50Side(int side, int runside, int maxmove, boolean running,
                boolean turning)
{
    if (!always_run_sr50 || !running || turning || runside <= 0)
    {
        return side;
    }

    return side * maxmove / runside;
}

#endif // __LIBRETRO__
