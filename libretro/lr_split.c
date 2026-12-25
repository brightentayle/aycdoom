//
// AYCDoom - libretro port of Crispy Doom
//
// Splitscreen in Heretic, Hexen and Strife: the players of a local
// multiplayer game, or of a multiplayer demo, sharing one screen, as in
// DOOM (src/doom/d_split.c). Built into each of the three games with its
// own headers (LR_ENGINE_HERETIC, LR_ENGINE_HEXEN or LR_ENGINE_STRIFE).
//
// Each player has a view of its own on the screen (the layouts of
// lr_splitview.c, the same in every game), with a compact HUD made of the
// status bar's graphics (sb_bar.c; Strife: st_stuff.c, its Crispy HUD's),
// its own messages, crosshair, automap and palette (damage, item pickups;
// Hexen: poison, freezing; Strife: nukage). The views take turns at their
// places on the screen; the view tables are set up again when the next
// view has another size.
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

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#if defined(LR_ENGINE_HEXEN)
#include "h2def.h"
#elif defined(LR_ENGINE_STRIFE)
#include <ctype.h>
#include "doomdef.h"
#include "doomstat.h"
#include "hu_stuff.h"
#else
#include "doomdef.h"
#endif

#include "deh_str.h"
#include "i_swap.h"
#include "i_system.h"
#include "i_timer.h"
#include "i_video.h"
#include "m_misc.h"
#include "m_random.h"
#include "p_local.h"
#include "r_local.h"
#include "am_map.h"
#include "v_trans.h"
#include "v_video.h"
#include "w_wad.h"
#include "z_zone.h"

#include "s_sound.h"
#include "sounds.h"

#include "lr_split.h"
#include "lr_splitview.h"

lr_split_layout_t split_layout_2p = LR_SPLIT_HORIZONTAL;

//
// Level Warp's time and frag limits
//

int level_timelimit, fraglimit;

static int level_tics_left;

void LR_StartLevelLimits(void)
{
    level_tics_left = level_timelimit > 0 ? level_timelimit * 60 * TICRATE
                                          : 0;
}

// The frags of a player, as the HUD counts them: Heretic and Hexen take a
// player's own deaths off their own count (frags[self]), Strife adds them
// there, to be taken off (as DOOM).
static int PlayerFrags(int playernum)
{
    const player_t *const p = &players[playernum];
    int frags = 0;
    int i;

    for (i = 0; i < MAXPLAYERS; i++)
    {
#if defined(LR_ENGINE_STRIFE)
        frags += i != playernum ? p->frags[i] : -p->frags[i];
#else
        frags += p->frags[i];
#endif
    }

    return frags;
}

boolean LR_LevelLimitReached(void)
{
    int i;

    if (demoplayback || demorecording)
    {
        return false;
    }

    if (level_tics_left > 0 && --level_tics_left == 0)
    {
        return true;
    }

    if (fraglimit > 0 && deathmatch)
    {
        for (i = 0; i < MAXPLAYERS; i++)
        {
            if (playeringame[i] && PlayerFrags(i) >= fraglimit)
            {
                return true;
            }
        }
    }

    return false;
}

//
// The players' colors, and the tallies of more players than the game's
// intermission has room for
//

// On the automap and in the tallies: the game's own (am_map.c), then
// those of the players it does not have (their ramps in r_draw.c).
static const byte player_colors[MAXPLAYERS] =
{
#if defined(LR_ENGINE_HERETIC)
    // green, yellow, red, blue; gray, brown, purple, white, orange, pink,
    // lime, black, sky, tan, violet, navy
    220, 144, 150, 197,
    18, 79, 173, 35, 244, 165, 224, 0, 203, 108, 181, 192
#elif defined(LR_ENGINE_HEXEN)
    // blue, red, yellow, green, jade, white, hazel, purple; orange, pink,
    // black, sky, steel, sage, maroon, peach
    157, 177, 137, 198, 215, 32, 106, 234,
    207, 184, 0, 221, 77, 46, 170, 117
#else
    // Strife's (the seventh as its automap has it), then blue, white,
    // peach, orange, black (a dark gray on the black automap), sky,
    // brown, sage
    0x80, 0x40, 0xb0, 0x10, 0x30, 0x50, 0xa0, 0x60,
    114, 1, 164, 230, 22, 249, 200, 36
#endif
};

int LR_PlayerColor(int playernum)
{
    return playernum >= 0 && playernum < MAXPLAYERS ? player_colors[playernum]
                                                    : player_colors[0];
}

void LR_DrawColorBox(int x, int y, int w, int h, int color)
{
    const int x1 = MAX(0, (x + WIDESCREENDELTA) << crispy->hires);
    const int y1 = MAX(0, y << crispy->hires);
    const int x2 = MIN(SCREENWIDTH, (x + w + WIDESCREENDELTA) << crispy->hires);
    const int y2 = MIN(SCREENHEIGHT, (y + h) << crispy->hires);

    if (x2 > x1 && y2 > y1)
    {
#ifdef CRISPY_TRUECOLOR
        V_DrawFilledBox(x1, y1, x2 - x1, y2 - y1, pal_color[color]);
#else
        V_DrawFilledBox(x1, y1, x2 - x1, y2 - y1, color);
#endif
    }
}

#if defined(LR_ENGINE_HERETIC) || defined(LR_ENGINE_HEXEN)
// The players in the game, in *list; their number.
static int TallyPlayers(int *list)
{
    int i, n = 0;

    for (i = 0; i < MAXPLAYERS; i++)
    {
        if (playeringame[i])
        {
            list[n++] = i;
        }
    }

    return n;
}

int LR_TallyPlayers(void)
{
    int list[MAXPLAYERS];

    return TallyPlayers(list);
}

// A number centred on x, in the small font.
static void TallyNumber(int val, int x, int y)
{
    char buf[12];

    M_snprintf(buf, sizeof(buf), "%d", val);
    MN_DrTextA(buf, x - MN_TextAWidth(buf) / 2, y);
}

#define TALLY_BOX 6

void LR_DrawDeathTally(int top, int left, int right, int bottom, int totalx,
                       const int *totals, unsigned int winners,
                       boolean blink)
{
    int list[MAXPLAYERS];
    const int n = TallyPlayers(list);
    const int rows_top = top + TALLY_BOX + 3;
    int dx, dy, x0, i, j;

    if (n == 0)
    {
        return;
    }

    dx = n > 1 ? MIN(40, (right - left) / (n - 1)) : 0;
    dy = MIN(24, (bottom - rows_top) / n);
    x0 = (left + right) / 2 - dx * (n - 1) / 2;

    // the victims across the top, the killers down the left
    for (j = 0; j < n; j++)
    {
        LR_DrawColorBox(x0 + j * dx - TALLY_BOX / 2, top, TALLY_BOX,
                        TALLY_BOX, LR_PlayerColor(list[j]));
    }

    for (i = 0; i < n; i++)
    {
        const int y = rows_top + i * dy;
        const player_t *const p = &players[list[i]];

        LR_DrawColorBox(x0 - MAX(dx, 14) - TALLY_BOX / 2,
                        y + (dy > 8 ? 1 : 0), TALLY_BOX, TALLY_BOX,
                        LR_PlayerColor(list[i]));

        for (j = 0; j < n; j++)
        {
            TallyNumber(p->frags[list[j]], x0 + j * dx, y);
        }

        if (totals != NULL && !(blink && (winners & (1 << list[i]))))
        {
            TallyNumber(totals[list[i]], totalx, y);
        }
    }
}

#if defined(LR_ENGINE_HERETIC)
void LR_DrawCoopTally(int top, int bottom, const int *columns,
                      const int *kills, const int *items, const int *secrets)
{
    int list[MAXPLAYERS];
    const int n = TallyPlayers(list);
    const int *const values[3] = { kills, items, secrets };
    int dy, i, k;

    if (n == 0)
    {
        return;
    }

    dy = MIN(24, (bottom - top) / n);

    for (i = 0; i < n; i++)
    {
        const int y = top + i * dy;

        LR_DrawColorBox(30, y + (dy > 8 ? 1 : 0), TALLY_BOX, TALLY_BOX,
                        LR_PlayerColor(list[i]));

        for (k = 0; k < 3; k++)
        {
            char buf[12];

            M_snprintf(buf, sizeof(buf), "%d%%", values[k][list[i]]);
            MN_DrTextA(buf, columns[k] - MN_TextAWidth(buf) / 2, y);
        }
    }
}
#endif
#endif // LR_ENGINE_HERETIC || LR_ENGINE_HEXEN

//
// Spots for the players that a level has no start for
//

#if defined(LR_ENGINE_HEXEN)
#define SPOT_PLAYER_TYPE MT_PLAYER_FIGHTER
#else
#define SPOT_PLAYER_TYPE MT_PLAYER
#endif

static fixed_t spotpath_z, spotpath_height;

// Each line crossed on the way to a spot: one a player can walk through.
static boolean PIT_CheckSpotPath(intercept_t *in)
{
    line_t *const li = in->d.line;

    if (li->backsector == NULL || (li->flags & ML_BLOCKING))
    {
        return false;
    }

    P_LineOpening(li);

    return openrange >= spotpath_height
        && opentop - spotpath_z >= spotpath_height
        && openbottom - spotpath_z <= 24 * FRACUNIT;
}

boolean LR_SpotFree(const mapthing_t *spot)
{
    const fixed_t x = spot->x << FRACBITS;
    const fixed_t y = spot->y << FRACBITS;
    mobj_t *const mo = P_SpawnMobj(x, y, ONFLOORZ, SPOT_PLAYER_TYPE);
    boolean free;

#if !defined(LR_ENGINE_STRIFE)
    // (picking up nothing: it has no player; Strife's things are picked
    // up by players only)
    mo->flags &= ~MF_PICKUP;
    // (not over or under another thing either)
    mo->flags2 &= ~MF2_PASSMOBJ;
#endif
#if defined(LR_ENGINE_HEXEN)
    // (nor pushing a wall: no line special)
    mo->flags2 &= ~(MF2_PUSHWALL | MF2_IMPACT);
#endif
    free = P_CheckPosition(mo, x, y) && tmceilingz - tmfloorz >= mo->height;
    P_RemoveMobj(mo);

    return free;
}

boolean LR_SpotNear(const mapthing_t *base, fixed_t z, unsigned int k,
                    mapthing_t *spot)
{
    static const int angles[] = { 180, 90, 270, 135, 225, 45, 315, 0 };
    static const int distances[] = { 48, 64, 96, 128 };
    const fixed_t x0 = base->x << FRACBITS;
    const fixed_t y0 = base->y << FRACBITS;
    unsigned int deg;
    angle_t angle;
    fixed_t x, y;

    if (k >= arrlen(angles) * arrlen(distances))
    {
        return false;
    }

    deg = ((base->angle % 360 + 360) % 360 + angles[k % arrlen(angles)]) % 360;
    angle = (ANG45 / 45) * deg;
    x = x0 + distances[k / arrlen(angles)]
           * finecosine[angle >> ANGLETOFINESHIFT];
    y = y0 + distances[k / arrlen(angles)]
           * finesine[angle >> ANGLETOFINESHIFT];

    *spot = *base;
    spot->x = x >> FRACBITS;
    spot->y = y >> FRACBITS;
    spot->type = 0;
    x = spot->x << FRACBITS;
    y = spot->y << FRACBITS;

    // a floor not much higher, a way there to walk...
    if (R_PointInSubsector(x, y)->sector->floorheight - z > 24 * FRACUNIT)
    {
        return true;
    }

    spotpath_z = z;
    spotpath_height = mobjinfo[SPOT_PLAYER_TYPE].height;

    if (!P_PathTraverse(x0, y0, x, y, PT_ADDLINES, PIT_CheckSpotPath))
    {
        return true;
    }

    // ...and room to stand
    spot->type = LR_SpotFree(spot) ? base->type : 0;

    return true;
}

boolean LR_FindSpotNextToPlayers(int playernum, mapthing_t *spot)
{
    int i;
    unsigned int k;

    for (i = 0; i < MAXPLAYERS; i++)
    {
        mobj_t *const mo = players[i].mo;
        mapthing_t base;

        // a living player, in the map (not waiting to spawn)
        if (i == playernum || !playeringame[i] || mo == NULL
         || mo->player == NULL || mo->health <= 0
         || LR_PlayerWaiting(&players[i]))
        {
            continue;
        }

        memset(&base, 0, sizeof(base));
        base.x = mo->x >> FRACBITS;
        base.y = mo->y >> FRACBITS;
        base.angle = (int) (((unsigned long long) mo->angle * 360) >> 32);
        base.type = playernum + 1;

        for (k = 0; LR_SpotNear(&base, mo->z, k, spot); k++)
        {
            if (spot->type != 0)
            {
                return true;
            }
        }
    }

    return false;
}

boolean G_CheckSpot(int playernum, mapthing_t *mthing);
void P_SpawnPlayer(mapthing_t *mthing);

#if defined(LR_ENGINE_HEXEN)
#define SPAWN_SOUND SFX_TELEPORT
#define REBORN_START(i) (playerstarts[RebornPosition][i])
#else
#define SPAWN_SOUND sfx_telept
#define REBORN_START(i) (playerstarts[i])
#endif

// The body of a player is kept from what it would do as a spot is tested
// (picking up items there; Hexen: pushing walls), these flags off.
#if defined(LR_ENGINE_HEXEN)
#define TEST_FLAGS  MF_PICKUP
#define TEST_FLAGS2 (MF2_PUSHWALL | MF2_IMPACT)
#elif defined(LR_ENGINE_HERETIC)
#define TEST_FLAGS  MF_PICKUP
#define TEST_FLAGS2 0
#else
#define TEST_FLAGS  0   // (Strife's pickups are by players only)
#define TEST_FLAGS2 0
#endif

#if defined(LR_ENGINE_STRIFE)
#define FLAGS2(mo) (dummy_flags2)
static int dummy_flags2;
#else
#define FLAGS2(mo) ((mo)->flags2)
#endif

boolean LR_CheckSpot(int playernum, mapthing_t *spot)
{
    mobj_t *const mo = players[playernum].mo;
    int flags, flags2;
    boolean ok;

    // (Strife's first spawn of a level: G_CheckSpot looks at the players
    // spawned before)
    if (mo == NULL)
    {
        return G_CheckSpot(playernum, spot);
    }

    flags = mo->flags & TEST_FLAGS;
    flags2 = FLAGS2(mo) & TEST_FLAGS2;
    mo->flags &= ~TEST_FLAGS;
    FLAGS2(mo) &= ~TEST_FLAGS2;

    ok = G_CheckSpot(playernum, spot);

    mo->flags |= flags;
    FLAGS2(mo) |= flags2;

    return ok;
}

//
// Waiting players (see lr_split.h)
//

#define WAITING_FLAGS (MF_NOSECTOR | MF_NOBLOCKMAP)
#if defined(LR_ENGINE_STRIFE)
#define LIVING_FLAGS  (MF_SOLID | MF_SHOOTABLE)
#else
#define LIVING_FLAGS  (MF_SOLID | MF_SHOOTABLE | MF_PICKUP)
#endif

boolean LR_PlayerWaiting(const player_t *player)
{
    const mobj_t *const mo = player->mo;

    return mo != NULL && mo->player == player
        && (mo->flags & WAITING_FLAGS) == WAITING_FLAGS;
}

void LR_SpawnWaitingPlayer(mapthing_t *spot)
{
    player_t *const p = &players[spot->type - 1];
    mobj_t *mo;
    int i;

    P_SpawnPlayer(spot);
    mo = p->mo;

    P_UnsetThingPosition(mo);
    mo->flags = (mo->flags & ~LIVING_FLAGS) | WAITING_FLAGS;
    P_SetThingPosition(mo); // its subsector only

    // no weapon in its view
    for (i = 0; i < NUMPSPRITES; i++)
    {
        p->psprites[i].state = NULL;
    }

    p->viewz = p->oldviewz = mo->z + p->viewheight;
}

// Room at the spot for the waiting player: things (not over or under
// them), walls, the height.
static boolean RoomForWaitingPlayer(int playernum, mapthing_t *spot)
{
    mobj_t *const mo = players[playernum].mo;
    const fixed_t x = spot->x << FRACBITS;
    const fixed_t y = spot->y << FRACBITS;
    const fixed_t z = mo->z;
#if !defined(LR_ENGINE_STRIFE)
    const int flags2 = mo->flags2 & (TEST_FLAGS2 | MF2_PASSMOBJ);
#endif
    boolean room;

#if !defined(LR_ENGINE_STRIFE)
    mo->flags2 &= ~(TEST_FLAGS2 | MF2_PASSMOBJ);
#endif
    // on its floor there
    mo->z = R_PointInSubsector(x, y)->sector->floorheight;
    room = P_CheckPosition(mo, x, y) && tmceilingz - tmfloorz >= mo->height;
    mo->z = z;
#if !defined(LR_ENGINE_STRIFE)
    mo->flags2 |= flags2;
#endif

    return room;
}

// The waiting player spawns at the spot, in a teleport fog, as players
// respawn.
static void EndWaiting(int playernum, const mapthing_t *spot)
{
    player_t *const p = &players[playernum];
    mobj_t *const mo = p->mo;
    mobj_t *fog;
    unsigned int an;

    // (out of the blockmap and the sectors: nothing to unlink)
    mo->flags = (mo->flags & ~WAITING_FLAGS) | LIVING_FLAGS;
    mo->x = spot->x << FRACBITS;
    mo->y = spot->y << FRACBITS;
    P_SetThingPosition(mo);
    mo->floorz = mo->subsector->sector->floorheight;
    mo->ceilingz = mo->subsector->sector->ceilingheight;
    mo->z = mo->floorz;
    mo->momx = mo->momy = mo->momz = 0;
    mo->angle = ANG45 * (spot->angle / 45);

    // its feet in the water there, as P_SpawnMobj has them
#if defined(LR_ENGINE_HEXEN)
    mo->floorclip = (mo->flags2 & MF2_FLOORCLIP)
                 && P_GetThingFloorType(mo) >= FLOOR_LIQUID
                  ? 10 * FRACUNIT : 0;
#elif defined(LR_ENGINE_HERETIC)
    if ((mo->flags2 & MF2_FOOTCLIP) && P_GetThingFloorType(mo) != FLOOR_SOLID)
    {
        mo->flags2 |= MF2_FEETARECLIPPED;
    }
    else
    {
        mo->flags2 &= ~MF2_FEETARECLIPPED;
    }
#else
    if (P_GetTerrainType(mo) != FLOOR_SOLID)
    {
        mo->flags |= MF_FEETCLIPPED;
    }
    else
    {
        mo->flags &= ~MF_FEETCLIPPED;
    }
#endif

    // not interpolated from where it waited
    mo->oldx = mo->x;
    mo->oldy = mo->y;
    mo->oldz = mo->z;
    mo->oldangle = mo->angle;
    mo->interp = false;
    p->viewz = p->oldviewz = mo->z + p->viewheight;

    P_SetupPsprites(p);

    an = mo->angle >> ANGLETOFINESHIFT;
#if defined(LR_ENGINE_STRIFE)
    fog = P_SpawnMobj(mo->x + 20 * finecosine[an], mo->y + 20 * finesine[an],
                      mo->z, MT_TFOG);
#else
    fog = P_SpawnMobj(mo->x + 20 * finecosine[an], mo->y + 20 * finesine[an],
                      mo->z + TELEFOGHEIGHT, MT_TFOG);
#endif
    S_StartSound(fog, SPAWN_SOUND);
}

extern boolean netdemo;

int LR_UsableDeathmatchStarts(int count)
{
    int players = 0;
    int i;

    for (i = 0; i < MAXPLAYERS; i++)
    {
        players += playeringame[i] != 0;
    }

    if (count > VANILLA_DM_STARTS
     && (players <= 4
      || (players <= VANILLA_MAXPLAYERS
       && (demoplayback || netdemo || G_DemoRecording()))))
    {
        return VANILLA_DM_STARTS;
    }

    return count;
}

// The spots of a local deathmatch: the deathmatch starts, and on a map
// with fewer than four, the player starts too.
static int DeathMatchSpots(mapthing_t *spots)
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
        if (REBORN_START(i).type > 0)
        {
            spots[numspots++] = REBORN_START(i);
        }
    }

    if (numspots == 0)
    {
        I_Error("No deathmatch or player starts on this map");
    }

    return numspots;
}

#define MAXSPOTS (arrlen(deathmatchstarts) + MAXPLAYERS)

void LR_DeathMatchSpawnPlayer(int playernum)
{
    mapthing_t spots[MAXSPOTS];
    const int numspots = DeathMatchSpots(spots);
    int i, j;

    for (j = 0; j < 20; j++)
    {
        i = P_Random() % numspots;

        if (LR_CheckSpot(playernum, &spots[i]))
        {
            break;
        }
    }

    if (j == 20)
    {
        for (j = 0; j < numspots; j++)
        {
            i = (playernum + j) % numspots;

            if (LR_CheckSpot(playernum, &spots[i]))
            {
                break;
            }
        }

        if (j == numspots)
        {
            i = playernum % numspots;
            spots[i].type = playernum + 1;
            LR_SpawnWaitingPlayer(&spots[i]);
            return;
        }
    }

    spots[i].type = playernum + 1;
    P_SpawnPlayer(&spots[i]);
}

#if !defined(LR_ENGINE_STRIFE)
// Where a co-op player comes back: see LR_CoopRebornPlayer. A waiting
// player looks for room (RoomForWaitingPlayer) where a dead one looks with
// the game's G_CheckSpot; it looks next to the other players less often
// (it takes time).
static boolean CoopSpot(int playernum, boolean waiting, boolean nextto,
                        mapthing_t *spot)
{
#define CHECK(s) (waiting ? RoomForWaitingPlayer(playernum, (s))                           : G_CheckSpot(playernum, (s)))
#define LOCAL_CHECK(s) (waiting ? RoomForWaitingPlayer(playernum, (s))                                 : LR_CheckSpot(playernum, (s)))
#if defined(LR_ENGINE_HEXEN)
    const int numstarts = maxplayers;
#else
    const int numstarts = LOCALGAME ? localplayers : VANILLA_MAXPLAYERS;
#endif
    int i;

    *spot = REBORN_START(playernum);
    spot->type = playernum + 1;

    if (REBORN_START(playernum).type > 0 && CHECK(spot))
    {
        return true;
    }

    // (the starts there are of this level's players)
    for (i = 0; i < numstarts; i++)
    {
        if (REBORN_START(i).type <= 0)
        {
            continue;
        }

        *spot = REBORN_START(i);
        spot->type = playernum + 1; // fake as other player

        if (CHECK(spot))
        {
            return true;
        }
    }

    if (!LOCALGAME || G_DemoRecording())
    {
        return false;
    }

    if (nextto && LR_FindSpotNextToPlayers(playernum, spot)
     && LOCAL_CHECK(spot))
    {
        return true;
    }

    for (i = 0; i < deathmatch_p - deathmatchstarts; i++)
    {
        *spot = deathmatchstarts[i];
        spot->type = playernum + 1;

        if (LOCAL_CHECK(spot))
        {
            return true;
        }
    }

    return false;
#undef CHECK
#undef LOCAL_CHECK
}

boolean LR_CoopRebornPlayer(int playernum)
{
    mapthing_t spot;

    if (CoopSpot(playernum, false, true, &spot))
    {
        P_SpawnPlayer(&spot);
        return true;
    }

    if (LOCALGAME && !G_DemoRecording())
    {
        spot = REBORN_START(playernum);
        spot.type = playernum + 1;
        LR_SpawnWaitingPlayer(&spot);
        return true;
    }

    return false;
}
#endif

void LR_WaitingPlayerSpawns(int playernum)
{
    mapthing_t spot;

    if (deathmatch)
    {
        mapthing_t spots[MAXSPOTS];
        const int numspots = DeathMatchSpots(spots);
        int j;

        // in turn from the start of its turn (LR_DeathMatchSpawnPlayer)
        for (j = 0; j < numspots; j++)
        {
            spot = spots[(playernum + j) % numspots];
            spot.type = playernum + 1;

            if (RoomForWaitingPlayer(playernum, &spot))
            {
                EndWaiting(playernum, &spot);
                return;
            }
        }
    }
#if !defined(LR_ENGINE_STRIFE)
    else if (CoopSpot(playernum, true, (leveltime & 7) == 0, &spot))
    {
        EndWaiting(playernum, &spot);
    }
#endif
}

void AM_Start(void);
void AM_Stop(void);
void AM_initVariables(void);

// The players with their automap open (automapactive: any of them), one
// bit each.
static unsigned int automap_players;

// Each player's palette (damage, item pickups...), worked out at tic time
// like the status bar's, so that a menu or a paused game keeps it.
static int view_palettes[MAXPLAYERS];

#if defined(LR_ENGINE_STRIFE)
// Strife's messages: the HUD shows player 1's (players[].message, taken
// from it each tic), so each player's last one is kept here, shown for
// the HUD's time.
#define SPLIT_MESSAGESIZE 160

static char split_messages[MAXPLAYERS][SPLIT_MESSAGESIZE];
static int split_messagetics[MAXPLAYERS];

static void SplitMessagesTicker(int playernum)
{
    player_t *const p = &players[playernum];

    if (p->message != NULL)
    {
        char *c;

        M_StringCopy(split_messages[playernum], p->message,
                     sizeof(split_messages[playernum]));

        // Underscores are spaces, as Strife's HUD draws them (the names
        // of the items: "You picked up the energy_pod.")
        for (c = split_messages[playernum]; *c != '\0'; c++)
        {
            if (*c == '_')
            {
                *c = ' ';
            }
        }

        split_messagetics[playernum] = HU_MSGTIMEOUT;
        p->message = NULL;
    }
    else if (split_messagetics[playernum] > 0)
    {
        split_messagetics[playernum]--;
    }
}

void D_SplitRefreshMessage(int playernum)
{
    if (playernum >= 0 && playernum < MAXPLAYERS
     && split_messages[playernum][0] != '\0')
    {
        split_messagetics[playernum] = HU_MSGTIMEOUT;
    }
}
#else
// Heretic's and Hexen's: the player's own message, which stays after it
// is gone (messageTics), shows again for a message's time.
void D_SplitRefreshMessage(int playernum)
{
    player_t *p;

    if (playernum < 0 || playernum >= MAXPLAYERS)
    {
        return;
    }

    p = &players[playernum];

#if defined(LR_ENGINE_HEXEN)
    if (p->message[0] != '\0')
#else
    if (p->message != NULL)
#endif
    {
        p->messageTics = MESSAGETICS;
        BorderTopRefresh = true;
    }
}
#endif

boolean D_SplitMessageShown(int playernum)
{
    const player_t *const p = &players[playernum];

    if (crispy->screenshot)
    {
        return false;
    }

#if defined(LR_ENGINE_STRIFE)
    (void) p;

    return split_messagetics[playernum] > 0
        && split_messages[playernum][0] != '\0';
#elif defined(LR_ENGINE_HEXEN)
    return p->messageTics > 0 && p->message[0] != '\0';
#else
    return p->messageTics > 0 && p->message != NULL;
#endif
}

boolean D_SplitShortMessages(void)
{
    return D_SplitPlayers(NULL) >= 5;
}

// The short message of a locked door or switch: the name of the key in
// its color (Heretic's yellow, green and blue keys; Hexen's and Strife's
// keys, named for what they open or what they are, in gold), with a
// question mark, as DOOM's "RED KEY?". Each key's is made once, and kept:
// a message points to it (Heretic, Strife).
const char *D_SplitKeyMessage(const char *message, int key)
{
#if defined(LR_ENGINE_HERETIC)
    static const struct
    {
        const char *name;
        int color;
    } keys[NUM_KEY_TYPES] = {
        { "YELLOW", CR_GOLD },
        { "GREEN",  CR_GREEN },
        { "BLUE",   CR_BLUE },
    };
    static char texts[NUM_KEY_TYPES][32];
#elif defined(LR_ENGINE_HEXEN)
    static char texts[NUM_KEY_TYPES][32];
#else
    static char texts[NUMCARDS][32];
#endif

    if (!D_SplitShortMessages() || key < 0 || key >= (int) arrlen(texts))
    {
        return message;
    }

    if (texts[key][0] == '\0')
    {
#if defined(LR_ENGINE_HERETIC)
        M_snprintf(texts[key], sizeof(texts[key]), "%c%c%s%c%c KEY?",
                   cr_esc, '0' + keys[key].color, keys[key].name,
                   cr_esc, '0' + CR_NONE);
#else
        char name[24];
#if defined(LR_ENGINE_HEXEN)
        // ("STEEL KEY")
        M_StringCopy(name, TextKeyMessages[key], sizeof(name));
#else
        // (the key's item: "Prison_Key", "ID_Card"...)
        const char *const item = mobjinfo[MT_KEY_BASE + key].name;
        char *c;

        M_StringCopy(name, item != NULL ? item : "KEY", sizeof(name));

        for (c = name; *c != '\0'; c++)
        {
            *c = *c == '_' ? ' ' : toupper((unsigned char) *c);
        }
#endif
        M_snprintf(texts[key], sizeof(texts[key]), "%c%c%s%c%c?",
                   cr_esc, '0' + CR_GOLD, name, cr_esc, '0' + CR_NONE);
#endif
    }

    return texts[key];
}

//
// The players on the screen
//

int D_SplitPlayers(int *list)
{
    int n = 0;
    int i;

    if (LOCALGAME)
    {
        for (i = 0; i < localplayers && i < LR_MAXSPLITVIEWS; i++)
        {
            if (list != NULL)
            {
                list[n] = i;
            }

            n++;
        }
    }
    else if (demoplayback)
    {
        // A multiplayer demo: the players in it, in their order.
        for (i = 0; i < MAXPLAYERS && n < LR_MAXSPLITVIEWS; i++)
        {
            if (playeringame[i])
            {
                if (list != NULL)
                {
                    list[n] = i;
                }

                n++;
            }
        }
    }

    return n > 1 ? n : 0;
}

boolean D_SplitActive(void)
{
    return gamestate == GS_LEVEL && D_SplitPlayers(NULL) > 1;
}

boolean D_SplitPlayerShown(int playernum)
{
    int list[LR_MAXSPLITVIEWS];
    const int n = D_SplitActive() ? D_SplitPlayers(list) : 0;
    int i;

    for (i = 0; i < n; i++)
    {
        if (list[i] == playernum)
        {
            return true;
        }
    }

    return false;
}

// The player of the first view (player 1), whose automap is the automap's
// own state, opened with the keyboard and player 1's gamepad.
int D_SplitFirstPlayer(void)
{
    int list[LR_MAXSPLITVIEWS];

    return D_SplitPlayers(list) > 0 ? list[0] : consoleplayer;
}

static void FillBlack(const lr_splitview_t *r)
{
    if (r->w > 0 && r->h > 0)
    {
#ifndef CRISPY_TRUECOLOR
        V_DrawFilledBox(r->x, r->y, r->w, r->h, 0);
#else
        V_DrawFilledBox(r->x, r->y, r->w, r->h, I_MapRGB(0, 0, 0));
#endif
    }
}

//
// Sounds
//

mobj_t *D_SplitListener(const mobj_t *origin)
{
    mobj_t *best = NULL;
    fixed_t best_dist = INT_MAX;
    int list[LR_MAXSPLITVIEWS];
    const int n = D_SplitActive() ? D_SplitPlayers(list) : 0;
    int k;

    if (n == 0)
    {
        return NULL;
    }

    for (k = 0; k < n; k++)
    {
        const int i = list[k];
        mobj_t *const mo = players[i].mo;
        fixed_t adx, ady, dist;

        if (!playeringame[i] || mo == NULL)
        {
            continue;
        }

        // the player's own sound
        if (origin == NULL || origin == mo)
        {
            if (origin == mo || best == NULL)
            {
                best = mo;
            }

            if (origin == mo)
            {
                return mo;
            }

            continue;
        }

        adx = abs(mo->x - origin->x);
        ady = abs(mo->y - origin->y);
        dist = adx + ady - ((adx < ady ? adx : ady) >> 1);

        if (dist < best_dist)
        {
            best_dist = dist;
            best = mo;
        }
    }

    return best;
}

//
// Automaps
//

boolean D_SplitAutomapOpen(int player)
{
    return automapactive && player >= 0 && player < MAXPLAYERS
        && (automap_players & (1u << player)) != 0;
}

static void OpenAutomap(int player)
{
    if (!automapactive)
    {
        automap_players = 0;
        AM_Start();
    }
    else if (player == D_SplitFirstPlayer())
    {
        // Player 1's automap is the automap's own state: start it afresh.
        AM_initVariables();
    }

    automap_players |= 1u << player;
}

void D_SplitCloseAutomap(int player)
{
    if (!D_SplitAutomapOpen(player))
    {
        return;
    }

    automap_players &= ~(1u << player);

    if (automap_players == 0)
    {
        AM_Stop();
    }

    // No interpolation from the weapon's place before the automap.
    pspr_interp = false;
}

void D_SplitToggleAutomap(int player)
{
    if (player < 0 || player >= MAXPLAYERS)
    {
        return;
    }

    if (D_SplitAutomapOpen(player))
    {
        D_SplitCloseAutomap(player);
    }
    else
    {
        OpenAutomap(player);
    }
}

//
// Palettes
//

void D_SplitStart(void)
{
    memset(view_palettes, 0, sizeof(view_palettes));
#if defined(LR_ENGINE_STRIFE)
    memset(split_messagetics, 0, sizeof(split_messagetics));
#endif
}

void D_SplitTicker(void)
{
    int list[LR_MAXSPLITVIEWS];
    const int n = D_SplitPlayers(list);
    int i;

    for (i = 0; i < n; i++)
    {
        const int playernum = list[i];
        const player_t *const p = &players[playernum];

        view_palettes[playernum] = playeringame[playernum] && p->mo != NULL
                                 ? SB_PlayerPalette(p) : 0;
#if defined(LR_ENGINE_STRIFE)
        SplitMessagesTicker(playernum);
#endif
    }

    // An automap whose player has left the screen closes.
    if (automapactive && n == 0)
    {
        automap_players = 0;
    }
}

//
// Messages: the game's small font (Heretic and Hexen: FONTA; Strife: the
// HUD's, STCFN), word wrapped to the view (Hexen: its yellow one, FONTAY,
// for the yellow messages).
//

#if defined(LR_ENGINE_STRIFE)

// A character of the font, as the HUD's text lines draw it (upper case,
// none of the characters the font has not).
static int FontChar(int c)
{
    c = toupper(c);

    if (c < HU_FONTSTART || c > HU_FONTEND)
    {
        return ' ';
    }

    return c;
}

// The patch of a character, NULL for a space.
static patch_t *FontPatch(int c)
{
    c = FontChar(c);

    return c == ' ' ? NULL : hu_font[c - HU_FONTSTART];
}

static int CharWidth(int c)
{
    patch_t *const patch = FontPatch(c);

    return patch != NULL ? SHORT(patch->width) : 4;
}

static int LineHeight(void)
{
    return SHORT(hu_font[0]->height) + 1;
}

#else

#if defined(LR_ENGINE_HEXEN)
static boolean font_yellow;
#endif

static int FontABase(void)
{
    static int base = -1;
#if defined(LR_ENGINE_HEXEN)
    static int yellow_base = -1;

    if (font_yellow)
    {
        if (yellow_base < 0)
        {
            yellow_base = W_GetNumForName("FONTAY_S") + 1;
        }

        return yellow_base;
    }
#endif

    if (base < 0)
    {
        base = W_GetNumForName(DEH_String("FONTA_S")) + 1;
    }

    return base;
}

// A character of the font, as MN_DrTextA() draws it (no lower case, no
// characters the font has not).
static int FontChar(int c)
{
    if ((c > 'Z' + 1 && c < 'a') || c > 'z')
    {
        return ' ';
    }

    if (c >= 'a' && c <= 'z')
    {
        return c + 'A' - 'a';
    }

    return c;
}

// The patch of a character, NULL for a space.
static patch_t *FontPatch(int c)
{
    c = FontChar(c);

    return c < 33 ? NULL : W_CacheLumpNum(FontABase() + c - 33, PU_CACHE);
}

static int CharWidth(int c)
{
    patch_t *const patch = FontPatch(c);

    return patch != NULL ? SHORT(patch->width) - 1 : 5;
}

static int LineHeight(void)
{
    return 9;
}

#endif

// A color code in a text (cr_esc and the color's digit, as Crispy's
// crstr[]: the short key messages): the color, else -1. The text goes on
// in it, or in the color it started with (CR_NONE).
static int TextColor(const char *s)
{
    return s[0] == cr_esc && s[1] >= '0' && s[1] < '0' + CRMAX
         ? s[1] - '0' : -1;
}

static byte *text_translation;

static void DrawSpan(int x, int y, int maxx, const char *s, const char *end)
{
    for (; s < end && *s != '\0'; s++)
    {
        const int color = TextColor(s);
        patch_t *patch;
        int w;

        if (color >= 0)
        {
            dp_translation = color == CR_NONE ? text_translation : cr[color];
            s++;
            continue;
        }

        patch = FontPatch((unsigned char) *s);
        w = CharWidth((unsigned char) *s);

        if (x + w > maxx)
        {
            break;
        }

        if (patch != NULL)
        {
            V_DrawPatch(x, y, patch);
        }

        x += w;
    }
}

// Text word wrapped to the lines that fit from x to maxx (a word too long
// for a line goes on over the next one), each of them centered there or
// not, from y down to maxy at most. Returns the number of lines, drawn or
// (draw false) not.
static int WrapText(int x, int y, int maxx, int maxy, boolean center,
                    const char *text, boolean draw)
{
    const int lineheight = LineHeight();
    const char *s = text;
    int lines = 0;

    text_translation = dp_translation;

    while (*s != '\0' && y + lineheight - 1 <= maxy)
    {
        const char *p, *end = NULL, *next = NULL;
        int w = 0, endw = 0;

        while (*s == ' ')
        {
            s++;
        }

        for (p = s; ; p++)
        {
            if (*p == '\0' || *p == '\n')
            {
                end = p;
                endw = w;
                next = (*p == '\n') ? p + 1 : p;
                break;
            }

            if (*p == ' ')
            {
                end = p;
                endw = w;
                next = p + 1;
            }

            // (a color code takes no room)
            if (TextColor(p) >= 0)
            {
                p++;
                continue;
            }

            w += CharWidth((unsigned char) *p);

            if (w > maxx - x)
            {
                if (end == NULL || end == s)
                {
                    end = (p > s) ? p : p + 1;
                    endw = w - ((p > s) ? CharWidth((unsigned char) *p) : 0);
                    next = end;
                }
                break;
            }
        }

        if (draw)
        {
            DrawSpan(center ? x + MAX(0, (maxx - x - endw) / 2) : x, y,
                     maxx, s, end);
        }

        s = next;
        y += lineheight;
        lines++;
    }

    dp_translation = text_translation;

    return lines;
}


// The messages of a player in its view: top left, before what the HUD
// draws on the top line (msgmaxx); the centered one (a secret found) in
// the middle, in gold.
static void DrawMessages(const player_t *p, int vx, int vy, int vw, int vh,
                         int msgmaxx)
{
    const int playernum = p - players;

#if defined(LR_ENGINE_STRIFE)
    (void) vw;

    if (D_SplitMessageShown(playernum))
    {
        WrapText(vx + 2, vy + 2, msgmaxx, vy + vh - 2, false,
                 split_messages[playernum], true);
    }
#elif defined(LR_ENGINE_HEXEN)
    // (Hexen's messages are yellow or not, and none is centered)
    (void) vw;

    if (D_SplitMessageShown(playernum))
    {
        font_yellow = p->yellowMessage != 0;
        WrapText(vx + 2, vy + 2, msgmaxx, vy + vh - 2, false, p->message,
                 true);
        font_yellow = false;
    }
#else
    if (D_SplitMessageShown(playernum))
    {
        WrapText(vx + 2, vy + 2, msgmaxx, vy + vh - 2, false, p->message,
                 true);
    }

    if (p->centerMessageTics > 0 && p->centerMessage != NULL)
    {
        dp_translation = cr[CR_GOLD];
        WrapText(vx + 2, vy + vh / 2 - 24, vx + vw - 2, vy + vh - 2, true,
                 p->centerMessage, true);
        dp_translation = NULL;
    }
#endif
}

// The view of a player waiting for room to spawn (see LR_PlayerWaiting).
static void DrawWaiting(int vx, int vy, int vw, int vh, boolean small)
{
    if (small)
    {
        WrapText(vx + 2, vy + 2, vx + vw - 2, vy + vh - 2, false,
                 "RESPAWNING", true);
    }
    else
    {
        const char *const text = "WAITING TO RESPAWN";
        const int lines = WrapText(vx + 2, 0, vx + vw - 2, vh, true, text,
                                   false);

        WrapText(vx + 2, vy + (vh - lines * LineHeight()) / 2, vx + vw - 2,
                 vy + vh - 2, true, text, true);
    }
}

//
// The views
//

void D_SplitDrawer(void)
{
    static int last_w[LR_MAXSPLITVIEWS], last_h[LR_MAXSPLITVIEWS];
    int list[LR_MAXSPLITVIEWS];
    lr_splitview_t views[LR_MAXSPLITVIEWS];
    lr_splitview_t gaps[2];
    i_viewpalette_t palettes[LR_MAXSPLITVIEWS];
    const boolean saved_automapactive = automapactive;
    const int numplayers = D_SplitPlayers(list);
    int numviews, numgaps;
    int i;

    numviews = LR_SplitViews(numplayers, split_layout_2p, views, gaps,
                             &numgaps);

    if (numgaps < 0)
    {
        const lr_splitview_t screen = { 0, 0, SCREENWIDTH, SCREENHEIGHT };

        FillBlack(&screen);
        numgaps = 0;
    }

    for (i = 0; i < numviews; i++)
    {
        const int playernum = i < numplayers ? list[i] : -1;
        player_t *const p = playernum >= 0 ? &players[playernum] : NULL;
        const lr_splitview_t *const view = &views[i];
        const int vx = (view->x >> crispy->hires) - WIDESCREENDELTA;
        const int vy = view->y >> crispy->hires;
        const int vw = view->w >> crispy->hires;
        const int vh = view->h >> crispy->hires;
        int msgmaxx;

        palettes[i].x = view->x;
        palettes[i].y = view->y;
        palettes[i].w = view->w;
        palettes[i].h = view->h;
        palettes[i].palette = 0;

        if (p == NULL || !playeringame[playernum] || p->mo == NULL)
        {
            FillBlack(view);
            continue;
        }

        // The view tables for the view's size (the full screen ones come
        // back with R_ExecuteSetViewSize). A view whose size changed does
        // not interpolate its weapon from its former place.
        if (!r_splitview || scaledviewwidth != view->w || viewheight != view->h)
        {
            R_SetSplitViewSize(view->w, view->h);
        }

        if (last_w[i] != view->w || last_h[i] != view->h)
        {
            last_w[i] = view->w;
            last_h[i] = view->h;
            pspr_interp_view[i] = false;
        }

        R_InitBufferAt(view->x, view->y, view->w, view->h);
        r_viewindex = i;
        automapactive = saved_automapactive
                     && (automap_players & (1u << playernum)) != 0;

        // Only the walls seen are marked with the automap open (in the
        // automap's overlay mode, the view is drawn under it).
        R_RenderPlayerView(p);

        if (automapactive)
        {
            const boolean saved_pspr_interp = pspr_interp;

            AM_SetSplitView(view->w, view->h);
            AM_DrawSplitView(playernum, i == 0, view->x, view->y);

            // The automap stops the weapon's interpolation: this view's.
            pspr_interp = saved_pspr_interp;

            if (!crispy->automapoverlay)
            {
                pspr_interp_view[i] = false;
            }
        }

        // A player waiting for room to spawn: that alone, in the middle,
        // or as a message with five views or more; else the HUD and the
        // messages.
        if (LR_PlayerWaiting(p))
        {
            DrawWaiting(vx, vy, vw, vh, numviews >= 5);
        }
        else
        {
            msgmaxx = SB_DrawSplitHUD(playernum, vx, vy, vw, vh,
                                      numplayers > 5 ? SPLITHUD_NONE
                                      : numviews >= 5 ? SPLITHUD_SMALL
                                      : SPLITHUD_FULL);
            DrawMessages(p, vx, vy, vw, vh, msgmaxx);
        }

        palettes[i].palette = view_palettes[playernum];
    }

    r_viewindex = 0;
    automapactive = saved_automapactive;

    for (i = 0; i < numgaps; i++)
    {
        FillBlack(&gaps[i]);
    }

    I_SetViewPalettes(palettes, numviews);
}

void D_SplitLeave(void)
{
    memset(view_palettes, 0, sizeof(view_palettes));
    I_SetViewPalettes(NULL, 0);
    AM_SetSplitView(0, 0);
    R_ExecuteSetViewSize();
}

#endif
