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
// DESCRIPTION:
//	Intermission screens.
//


#include <stdio.h>
#include <stdlib.h>

#include "z_zone.h"

#include "m_misc.h"
#include "m_random.h"

#include "deh_main.h"
#include "deh_bexpars.h" // [crispy] bex_pars[]
#include "i_swap.h"
#include "i_system.h"

#include "w_wad.h"

#include "g_game.h"

#include "r_local.h"
#include "s_sound.h"

#include "doomstat.h"

// Data.
#include "sounds.h"

// Needs access to LFB.
#include "v_video.h"

#include "st_stuff.h" // [crispy] ST_DrawDemoTimer()
#include "wi_stuff.h"

#include "d_pwad.h" // [crispy] kex secret level
#ifdef __LIBRETRO__
#include "d_split.h"
#include "hu_stuff.h" // [AYCDoom] hu_font[], for the tallies of 7 to 16
#include "r_skins.h" // [AYCDoom] skin names, for the lists of 9 to 16
#include <ctype.h>

// [AYCDoom] the players of a local game are all marked as "you"
#define WI_IsMe(i) ((i) == me || D_SplitPlayerShown(i))
#else
#define WI_IsMe(i) ((i) == me)
#endif

//
// Data needed to add patches to full screen intermission pics.
// Patches are statistics messages, and animations.
// Loads of by-pixel layout and placement, offsets etc.
//


//
// Different vetween registered DOOM (1994) and
//  Ultimate DOOM - Final edition (retail, 1995?).
// This is supposedly ignored for commercial
//  release (aka DOOM II), which had 34 maps
//  in one episode. So there.
#define NUMEPISODES	4
#define NUMMAPS		9


// in tics
//U #define PAUSELEN		(TICRATE*2) 
//U #define SCORESTEP		100
//U #define ANIMPERIOD		32
// pixel distance from "(YOU)" to "PLAYER N"
//U #define STARDIST		10 
//U #define WK 1


// GLOBAL LOCATIONS
#define WI_TITLEY		2
#define WI_SPACINGY    		33

// SINGPLE-PLAYER STUFF
#define SP_STATSX		50
#define SP_STATSY		50

#define SP_TIMEX		16
#define SP_TIMEY		(ORIGHEIGHT-32)


// NET GAME STUFF
#define NG_STATSY		50
#define NG_STATSX		(32 + SHORT(star->width)/2 + 32*!dofrags)

#define NG_SPACINGX    		64


// DEATHMATCH STUFF
#define DM_MATRIXX		42
#define DM_MATRIXY		68

#define DM_SPACINGX		40

#define DM_TOTALSX		269

#define DM_KILLERSX		10
#define DM_KILLERSY		100
#define DM_VICTIMSX    		5
#define DM_VICTIMSY		50




typedef enum
{
    ANIM_ALWAYS,
    ANIM_RANDOM,
    ANIM_LEVEL

} animenum_t;

typedef struct
{
    int		x;
    int		y;
    
} point_t;


//
// Animation.
// There is another anim_t used in p_spec.
//
typedef struct
{
    animenum_t	type;

    // period in tics between animations
    int		period;

    // number of animation frames
    int		nanims;

    // location of animation
    point_t	loc;

    // ALWAYS: n/a,
    // RANDOM: period deviation (<256),
    // LEVEL: level
    int		data1;

    // ALWAYS: n/a,
    // RANDOM: random base period,
    // LEVEL: n/a
    int		data2; 

    // actual graphics for frames of animations
    patch_t*	p[3]; 

    // following must be initialized to zero before use!

    // next value of bcnt (used in conjunction with period)
    int		nexttic;

    // last drawn animation frame
    int		lastdrawn;

    // next frame number to animate
    int		ctr;
    
    // used by RANDOM and LEVEL when animating
    int		state;  

} anim_t;


static point_t lnodes[NUMEPISODES][NUMMAPS] =
{
    // Episode 0 World Map
    {
	{ 185, 164 },	// location of level 0 (CJ)
	{ 148, 143 },	// location of level 1 (CJ)
	{ 69, 122 },	// location of level 2 (CJ)
	{ 209, 102 },	// location of level 3 (CJ)
	{ 116, 89 },	// location of level 4 (CJ)
	{ 166, 55 },	// location of level 5 (CJ)
	{ 71, 56 },	// location of level 6 (CJ)
	{ 135, 29 },	// location of level 7 (CJ)
	{ 71, 24 }	// location of level 8 (CJ)
    },

    // Episode 1 World Map should go here
    {
	{ 254, 25 },	// location of level 0 (CJ)
	{ 97, 50 },	// location of level 1 (CJ)
	{ 188, 64 },	// location of level 2 (CJ)
	{ 128, 78 },	// location of level 3 (CJ)
	{ 214, 92 },	// location of level 4 (CJ)
	{ 133, 130 },	// location of level 5 (CJ)
	{ 208, 136 },	// location of level 6 (CJ)
	{ 148, 140 },	// location of level 7 (CJ)
	{ 235, 158 }	// location of level 8 (CJ)
    },

    // Episode 2 World Map should go here
    {
	{ 156, 168 },	// location of level 0 (CJ)
	{ 48, 154 },	// location of level 1 (CJ)
	{ 174, 95 },	// location of level 2 (CJ)
	{ 265, 75 },	// location of level 3 (CJ)
	{ 130, 48 },	// location of level 4 (CJ)
	{ 279, 23 },	// location of level 5 (CJ)
	{ 198, 48 },	// location of level 6 (CJ)
	{ 140, 25 },	// location of level 7 (CJ)
	{ 281, 136 }	// location of level 8 (CJ)
    }

};


//
// Animation locations for episode 0 (1).
// Using patches saves a lot of space,
//  as they replace 320x200 full screen frames.
//

#define ANIM(type, period, nanims, x, y, nexttic)            \
   { (type), (period), (nanims), { (x), (y) }, (nexttic),    \
     0, { NULL, NULL, NULL }, 0, 0, 0, 0 }


static anim_t epsd0animinfo[] =
{
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 224, 104, 0),
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 184, 160, 0),
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 112, 136, 0),
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 72, 112, 0),
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 88, 96, 0),
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 64, 48, 0),
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 192, 40, 0),
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 136, 16, 0),
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 80, 16, 0),
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 64, 24, 0),
};

static anim_t epsd1animinfo[] =
{
    ANIM(ANIM_LEVEL, TICRATE/3, 1, 128, 136, 1),
    ANIM(ANIM_LEVEL, TICRATE/3, 1, 128, 136, 2),
    ANIM(ANIM_LEVEL, TICRATE/3, 1, 128, 136, 3),
    ANIM(ANIM_LEVEL, TICRATE/3, 1, 128, 136, 4),
    ANIM(ANIM_LEVEL, TICRATE/3, 1, 128, 136, 5),
    ANIM(ANIM_LEVEL, TICRATE/3, 1, 128, 136, 6),
    ANIM(ANIM_LEVEL, TICRATE/3, 1, 128, 136, 7),
    ANIM(ANIM_LEVEL, TICRATE/3, 3, 192, 144, 8),
    ANIM(ANIM_LEVEL, TICRATE/3, 1, 128, 136, 8),
};

static anim_t epsd2animinfo[] =
{
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 104, 168, 0),
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 40, 136, 0),
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 160, 96, 0),
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 104, 80, 0),
    ANIM(ANIM_ALWAYS, TICRATE/3, 3, 120, 32, 0),
    ANIM(ANIM_ALWAYS, TICRATE/4, 3, 40, 0, 0),
};

static int NUMANIMS[NUMEPISODES] =
{
    arrlen(epsd0animinfo),
    arrlen(epsd1animinfo),
    arrlen(epsd2animinfo),
};

static anim_t *anims[NUMEPISODES] =
{
    epsd0animinfo,
    epsd1animinfo,
    epsd2animinfo
};


//
// GENERAL DATA
//

//
// Locally used stuff.
//

// States for single-player
#define SP_KILLS		0
#define SP_ITEMS		2
#define SP_SECRET		4
#define SP_FRAGS		6 
#define SP_TIME			8 
#define SP_PAR			ST_TIME

#define SP_PAUSE		1

// in seconds
#define SHOWNEXTLOCDELAY	4
//#define SHOWLASTLOCDELAY	SHOWNEXTLOCDELAY


// used to accelerate or skip a stage
static int		acceleratestage;

// wbs->pnum
static int		me;

 // specifies current state
static stateenum_t	state;

// contains information passed into intermission
static wbstartstruct_t*	wbs;

static wbplayerstruct_t* plrs;  // wbs->plyr[]

// used for general timing
static int 		cnt;  

// used for timing of background animation
static int 		bcnt;

// signals to refresh everything for one frame
static int 		firstrefresh; 

static int		cnt_kills[MAXPLAYERS];
static int		cnt_items[MAXPLAYERS];
static int		cnt_secret[MAXPLAYERS];
static int		cnt_time;
static int		cnt_par;
static int		cnt_pause;

// # of commercial levels
static int		NUMCMAPS = 32;


//
//	GRAPHICS
//

// You Are Here graphic
static patch_t*		yah[3] = { NULL, NULL, NULL }; 

// splat
static patch_t*		splat[2] = { NULL, NULL };

// %, : graphics
static patch_t*		percent;
static patch_t*		colon;

// 0-9 graphic
static patch_t*		num[10];

// minus sign
static patch_t*		wiminus;

// "Finished!" graphics
static patch_t*		finished;

// "Entering" graphic
static patch_t*		entering; 

// "secret"
static patch_t*		sp_secret;

 // "Kills", "Scrt", "Items", "Frags"
static patch_t*		kills;
static patch_t*		secret;
static patch_t*		items;
static patch_t*		frags;

// Time sucks.
static patch_t*		timepatch;
static patch_t*		par;
static patch_t*		sucks;

// "killers", "victims"
static patch_t*		killers;
static patch_t*		victims; 

// "Total", your face, your dead face
static patch_t*		total;
static patch_t*		star;
static patch_t*		bstar;

// "red P[1..MAXPLAYERS]"
static patch_t*		p[MAXPLAYERS];

// "gray P[1..MAXPLAYERS]"
static patch_t*		bp[MAXPLAYERS];

 // Name graphics of each level (centered)
static patch_t**	lnames;
// [crispy] prevent crashes with maps without map title graphics lump
static unsigned int	num_lnames;

// Buffer storing the backdrop
static patch_t *background;

//
// CODE
//

// slam background
void WI_slamBackground(void)
{
    V_DrawPatchFullScreen(background, false);
}

// The ticker is used to detect keys
//  because of timing issues in netgames.
boolean WI_Responder(event_t* ev)
{
    return false;
}


// Draws "<Levelname> Finished!"
void WI_drawLF(void)
{
    int y = WI_TITLEY;

#ifdef __LIBRETRO__
    // [AYCDoom] no "Finished!" (WIF) at the end of a deathmatch map: the
    // map's name only
    if (deathmatch)
    {
        if (wbs->last < num_lnames && lnames[wbs->last] != NULL
         && (gamemode != commercial || wbs->last < NUMCMAPS))
        {
            V_DrawPatch((ORIGWIDTH - SHORT(lnames[wbs->last]->width))/2,
                        y, lnames[wbs->last]);
        }
        return;
    }
#endif

    // [crispy] prevent crashes with maps without map title graphics lump
    if (wbs->last >= num_lnames || lnames[wbs->last] == NULL)
    {
        V_DrawPatch((ORIGWIDTH - SHORT(finished->width)) / 2, y, finished);
        return;
    }

    if (gamemode != commercial || wbs->last < NUMCMAPS)
    {
        // draw <LevelName> 
        V_DrawPatch((ORIGWIDTH - SHORT(lnames[wbs->last]->width))/2,
                    y, lnames[wbs->last]);

        // draw "Finished!"
        y += (5*SHORT(lnames[wbs->last]->height))/4;

        V_DrawPatch((ORIGWIDTH - SHORT(finished->width)) / 2, y, finished);
    }
    else if (wbs->last == NUMCMAPS)
    {
        // MAP33 - draw "Finished!" only
        V_DrawPatch((ORIGWIDTH - SHORT(finished->width)) / 2, y, finished);
    }
    else if (wbs->last > NUMCMAPS)
    {
        // > MAP33.  Doom bombs out here with a Bad V_DrawPatch error.
        // I'm pretty sure that doom2.exe is just reading into random
        // bits of memory at this point, but let's try to be accurate
        // anyway.  This deliberately triggers a V_DrawPatch error.

        patch_t tmp = { ORIGWIDTH, ORIGHEIGHT, 1, 1,
                        { 0, 0, 0, 0, 0, 0, 0, 0 } };

        V_DrawPatch(0, y, &tmp);
    }
}



// Draws "Entering <LevelName>"
void WI_drawEL(void)
{
    int y = WI_TITLEY;

    // [crispy] prevent crashes with maps without map title graphics lump
    if (wbs->next >= num_lnames || lnames[wbs->next] == NULL)
    {
        return;
    }

    // draw "Entering"
    V_DrawPatch((ORIGWIDTH - SHORT(entering->width))/2,
		y,
                entering);

    // draw level
	// [crispy] haleyjd: corrected to use height of entering, not map name
    y += (5*SHORT(entering->height))/4;
    V_DrawPatch((ORIGWIDTH - SHORT(lnames[wbs->next]->width))/2,
		y, 
                lnames[wbs->next]);

}

void
WI_drawOnLnode
( int		n,
  patch_t*	c[] )
{

    int		i;
    int		left;
    int		top;
    int		right;
    int		bottom;
    boolean	fits = false;

    i = 0;
    do
    {
	left = lnodes[wbs->epsd][n].x - SHORT(c[i]->leftoffset);
	top = lnodes[wbs->epsd][n].y - SHORT(c[i]->topoffset);
	right = left + SHORT(c[i]->width);
	bottom = top + SHORT(c[i]->height);

	if (left >= 0
	    && right < ORIGWIDTH
	    && top >= 0
	    && bottom < ORIGHEIGHT)
	{
	    fits = true;
	}
	else
	{
	    i++;
	}
    } while (!fits && i!=2 && c[i] != NULL);

    if (fits && i<2)
    {
	V_DrawPatch(lnodes[wbs->epsd][n].x,
                    lnodes[wbs->epsd][n].y,
		    c[i]);
    }
    else
    {
	// DEBUG
	printf("Could not place patch on level %d", n+1); 
    }
}



void WI_initAnimatedBack(boolean firstcall)
{
    int		i;
    anim_t*	a;

    if (gamemode == commercial)
	return;

    if (wbs->epsd > 2)
	return;

    for (i=0;i<NUMANIMS[wbs->epsd];i++)
    {
	a = &anims[wbs->epsd][i];

	// init variables
	// [crispy] Do not reset animation timers upon switching to "Entering" state
	// via WI_initShowNextLoc. Fixes notable blinking of Tower of Babel drawing
	// and the rest of animations from being restarted.
	if (firstcall)
	a->ctr = -1;

	// specify the next time to draw it
	if (a->type == ANIM_ALWAYS)
	    a->nexttic = bcnt + 1 + (M_Random()%a->period);
	else if (a->type == ANIM_RANDOM)
	    a->nexttic = bcnt + 1 + a->data2+(M_Random()%a->data1);
	else if (a->type == ANIM_LEVEL)
	    a->nexttic = bcnt + 1;
    }

}

void WI_updateAnimatedBack(void)
{
    int		i;
    anim_t*	a;

    if (gamemode == commercial)
	return;

    if (wbs->epsd > 2)
	return;

    for (i=0;i<NUMANIMS[wbs->epsd];i++)
    {
	a = &anims[wbs->epsd][i];

	if (bcnt == a->nexttic)
	{
	    switch (a->type)
	    {
	      case ANIM_ALWAYS:
		if (++a->ctr >= a->nanims) a->ctr = 0;
		a->nexttic = bcnt + a->period;
		break;

	      case ANIM_RANDOM:
		a->ctr++;
		if (a->ctr == a->nanims)
		{
		    a->ctr = -1;
		    a->nexttic = bcnt+a->data2+(M_Random()%a->data1);
		}
		else a->nexttic = bcnt + a->period;
		break;
		
	      case ANIM_LEVEL:
		// gawd-awful hack for level anims
		if (!(state == StatCount && i == 7)
		    && wbs->next == a->data1)
		{
		    a->ctr++;
		    if (a->ctr == a->nanims) a->ctr--;
		    a->nexttic = bcnt + a->period;
		}
		break;
	    }
	}

    }

}

void WI_drawAnimatedBack(void)
{
    int			i;
    anim_t*		a;

    if (gamemode == commercial)
	return;

    if (wbs->epsd > 2)
	return;

    for (i=0 ; i<NUMANIMS[wbs->epsd] ; i++)
    {
	a = &anims[wbs->epsd][i];

	if (a->ctr >= 0)
	    V_DrawPatch(a->loc.x, a->loc.y, a->p[a->ctr]);
    }

    // [crispy] show Fortress of Mystery if it has been completed
    if (wbs->epsd == 1 && wbs->didsecret)
    {
	a = &anims[wbs->epsd][7];

	V_DrawPatch(a->loc.x, a->loc.y, a->p[a->nanims - 1]);
    }
}

//
// Draws a number.
// If digits > 0, then use that many digits minimum,
//  otherwise only use as many as necessary.
// Returns new x position.
//

int
WI_drawNum
( int		x,
  int		y,
  int		n,
  int		digits )
{

    int		fontwidth = SHORT(num[0]->width);
    int		neg;
    int		temp;

    if (digits < 0)
    {
	if (!n)
	{
	    // make variable-length zeros 1 digit long
	    digits = 1;
	}
	else
	{
	    // figure out # of digits in #
	    digits = 0;
	    temp = n;

	    while (temp)
	    {
		temp /= 10;
		digits++;
	    }
	}
    }

    neg = n < 0;
    if (neg)
	n = -n;

    // if non-number, do not draw it
    if (n == 1994)
	return 0;

    // draw the new number
    while (digits--)
    {
	x -= fontwidth;
	V_DrawPatch(x, y, num[ n % 10 ]);
	n /= 10;
    }

    // draw a minus sign if necessary
    if (neg && wiminus)
	V_DrawPatch(x-=8, y, wiminus);

    return x;

}

void
WI_drawPercent
( int		x,
  int		y,
  int		p )
{
    if (p < 0)
	return;

    V_DrawPatch(x, y, percent);
    WI_drawNum(x, y, p, -1);
}



//
// Display level completion time and par,
//  or "sucks" message if overflow.
//
void
WI_drawTime
( int		x,
  int		y,
  int		t,
  boolean	suck )
{

    int		div;
    int		n;

    if (t<0)
	return;

    if (t <= 61*59 || !suck)
    {
	div = 1;

	do
	{
	    n = (t / div) % 60;
	    x = WI_drawNum(x, y, n, 2) - SHORT(colon->width);
	    div *= 60;

	    // draw
	    if (div==60 || t / div)
		V_DrawPatch(x, y, colon);
	    
	} while (t / div && div < 3600);

	// [crispy] print at most in hhhh:mm:ss format
	if ((n = (t / div)))
	{
	    x = WI_drawNum(x, y, n, -1);
	}
    }
    else
    {
	// "sucks"
	V_DrawPatch(x - SHORT(sucks->width), y, sucks); 
    }
}


void WI_End(void)
{
    void WI_unloadData(void);
    WI_unloadData();
}

void WI_initNoState(void)
{
    state = NoState;
    acceleratestage = 0;
    cnt = 10;
}

void WI_updateNoState(void) {

    WI_updateAnimatedBack();

    if (!--cnt)
    {
        // Don't call WI_End yet.  G_WorldDone doesnt immediately 
        // change gamestate, so WI_Drawer is still going to get
        // run until that happens.  If we do that after WI_End
        // (which unloads all the graphics), we're in trouble.
	//WI_End();
	G_WorldDone();
    }

}

static boolean		snl_pointeron = false;

#ifdef __LIBRETRO__
// [AYCDoom] Fix Intermission Delay: DOOM II shows the screen of the level
// being entered as DOOM does (until the next press, 4 seconds at most)
// rather than going on to the level at once.
boolean fix_intermission_delay = false;

// This intermission shows that screen in DOOM II.
static boolean snl_commercial;

// Whether a level of DOOM II follows: not after MAP30, nor after the last
// level of No Rest for the Living or of the Master Levels. (WI_drawShowNextLoc
// tells MAP30 by next being 30, which the secret exit of MAP15 to MAP31 has
// too: in DOOM II that screen only showed for 10 tics.)
static boolean WI_CommercialEntering(void)
{
    extern boolean secretexit;

    if ((gamemission == pack_nerve && wbs->last == 7) ||
        (gamemission == pack_master && wbs->last == 19 && !secretexit) ||
        (gamemission == pack_master && !D_CheckMasterlevelKex() && wbs->last == 20))
        return false;

    return wbs->last != 29;
}
#endif

// Whether the stats are followed by the screen of the next level (DOOM),
// or the level comes at once (DOOM II).
static boolean WI_ShowsNextLoc(void)
{
    if (gamemode != commercial)
        return true;

#ifdef __LIBRETRO__
    // [AYCDoom] Not in demos, recorded or played back, whose timing it
    // would change, nor in network games (local ones are fine).
    snl_commercial = fix_intermission_delay && !demoplayback && !demorecording
        && (!netgame || LOCALGAME) && WI_CommercialEntering();
    return snl_commercial;
#else
    return false;
#endif
}


void WI_initShowNextLoc(void)
{
    // [crispy] display tally screen after ExM8
    if ((gamemode != commercial && gamemap == 8) || (gameversion == exe_chex && gamemap == 5))
    {
	G_WorldDone();
	return;
    }

    state = ShowNextLoc;
    acceleratestage = 0;
    cnt = SHOWNEXTLOCDELAY * TICRATE;

    WI_initAnimatedBack(false);
}

void WI_updateShowNextLoc(void)
{
    WI_updateAnimatedBack();

    if (!--cnt || acceleratestage)
	WI_initNoState();
    else
	snl_pointeron = (cnt & 31) < 20;
}

void WI_drawShowNextLoc(void)
{

    int		i;
    int		last;
    extern boolean secretexit; // [crispy] Master Level support

    WI_slamBackground();

    // draw animated background
    WI_drawAnimatedBack(); 

    if ( gamemode != commercial)
    {
  	if (wbs->epsd > 2)
	{
	    WI_drawEL();
	    return;
	}
	
	last = (wbs->last == 8 || wbs->last == 9) ? wbs->next - 1 : wbs->last; // [crispy] support E1M10 "Sewers"

	// draw a splat on taken cities.
	for (i=0 ; i<=last ; i++)
	    WI_drawOnLnode(i, splat);

	// splat the secret level?
	if (wbs->didsecret)
	    WI_drawOnLnode(8, splat);

	// [crispy] the splat for E1M10 "Sewers" is drawn only once,
	// i.e. now, when returning from the level
	// (and this is not going to change)
	if (crispy->havee1m10 && wbs->epsd == 0 && wbs->last == 9)
	{
	    wbs->epsd = 1;
	    WI_drawOnLnode(0, splat);
	    wbs->epsd = 0;
	}

	// draw flashing ptr
	if (snl_pointeron)
	    WI_drawOnLnode(wbs->next, yah); 
    }

    if ((gamemission == pack_nerve && wbs->last == 7) ||
        (gamemission == pack_master && wbs->last == 19 && !secretexit) ||
        (gamemission == pack_master && !D_CheckMasterlevelKex() && wbs->last == 20))
        return;

    // draws which level you are entering..
#ifdef __LIBRETRO__
    // [AYCDoom] Fix Intermission Delay: MAP31 too
    if (snl_commercial)
	WI_drawEL();
    else
#endif
    if ( (gamemode != commercial)
	 || wbs->next != 30)
	WI_drawEL();  

}

void WI_drawNoState(void)
{
    snl_pointeron = true;
    WI_drawShowNextLoc();
}

int WI_fragSum(int playernum)
{
    int		i;
    int		frags = 0;
    
    for (i=0 ; i<MAXPLAYERS ; i++)
    {
	if (playeringame[i]
	    && i!=playernum)
	{
	    frags += plrs[playernum].frags[i];
	}
    }

	
    // JDC hack - negative frags.
    frags -= plrs[playernum].frags[playernum];
    // UNUSED if (frags < 0)
    // 	frags = 0;

    return frags;
}



static int		dm_state;
static int		dm_frags[MAXPLAYERS][MAXPLAYERS];
static int		dm_totals[MAXPLAYERS];



void WI_initDeathmatchStats(void)
{

    int		i;
    int		j;

    state = StatCount;
    acceleratestage = 0;
    dm_state = 1;

    cnt_pause = TICRATE;

    for (i=0 ; i<MAXPLAYERS ; i++)
    {
	if (playeringame[i])
	{
	    for (j=0 ; j<MAXPLAYERS ; j++)
		if (playeringame[j])
		    dm_frags[i][j] = 0;

	    dm_totals[i] = 0;
	}
    }
    
    WI_initAnimatedBack(true);
}



void WI_updateDeathmatchStats(void)
{

    int		i;
    int		j;
    
    boolean	stillticking;

    WI_updateAnimatedBack();

    if (acceleratestage && dm_state != 4)
    {
	acceleratestage = 0;

	for (i=0 ; i<MAXPLAYERS ; i++)
	{
	    if (playeringame[i])
	    {
		for (j=0 ; j<MAXPLAYERS ; j++)
		    if (playeringame[j])
			dm_frags[i][j] = plrs[i].frags[j];

		dm_totals[i] = WI_fragSum(i);
	    }
	}
	

	S_StartSoundOptional(0, sfx_inttot, sfx_barexp); // [NS] Optional inter sounds.
	dm_state = 4;
    }

    
    if (dm_state == 2)
    {
	if (!(bcnt&3))
	    S_StartSoundOptional(0, sfx_inttic, sfx_pistol); // [NS] Optional inter sounds.
	
	stillticking = false;

	for (i=0 ; i<MAXPLAYERS ; i++)
	{
	    if (playeringame[i])
	    {
		for (j=0 ; j<MAXPLAYERS ; j++)
		{
		    if (playeringame[j]
			&& dm_frags[i][j] != plrs[i].frags[j])
		    {
			if (plrs[i].frags[j] < 0)
			    dm_frags[i][j]--;
			else
			    dm_frags[i][j]++;

			if (dm_frags[i][j] > 99)
			    dm_frags[i][j] = 99;

			if (dm_frags[i][j] < -99)
			    dm_frags[i][j] = -99;
			
			stillticking = true;
		    }
		}
		dm_totals[i] = WI_fragSum(i);

		if (dm_totals[i] > 99)
		    dm_totals[i] = 99;
		
		if (dm_totals[i] < -99)
		    dm_totals[i] = -99;
	    }
	    
	}
	if (!stillticking)
	{
	    S_StartSoundOptional(0, sfx_inttot, sfx_barexp); // [NS] Optional inter sounds.
	    dm_state++;
	}

    }
    else if (dm_state == 4)
    {
	if (acceleratestage)
	{
	    S_StartSoundOptional(0, sfx_intdms, sfx_slop); // [NS] Optional inter sounds.

	    if (WI_ShowsNextLoc())
		WI_initShowNextLoc();
	    else
		WI_initNoState();
	}
    }
    else if (dm_state & 1)
    {
	if (!--cnt_pause)
	{
	    dm_state++;
	    cnt_pause = TICRATE;
	}
    }
}



#ifdef __LIBRETRO__
// [AYCDoom] Five to eight players: the tallies' rows (and the deathmatch
// tally's columns) closer together, to fit the screen; the player
// backgrounds, which then overlap, under the numbers.
static int WI_NumPlayers(void)
{
    int i, n = 0;

    for (i = 0; i < MAXPLAYERS; i++)
    {
	n += playeringame[i] != 0;
    }

    return n;
}

// A number in the HUD font, right-aligned at x; returns where it starts.
static int WI_drawSmallNum(int x, int y, int n)
{
    const boolean neg = n < 0;

    if (neg)
	n = -n;

    do
    {
	patch_t *const digit = hu_font['0' + n % 10 - HU_FONTSTART];

	x -= SHORT(digit->width);
	V_DrawPatch(x, y, digit);
	n /= 10;
    } while (n > 0);

    if (neg)
    {
	patch_t *const minus = hu_font['-' - HU_FONTSTART];

	x -= SHORT(minus->width);
	V_DrawPatch(x, y, minus);
    }

    return x;
}

static int WI_smallNumWidth(int n)
{
    int width = n < 0 ? SHORT(hu_font['-' - HU_FONTSTART]->width) : 0;

    n = abs(n);

    do
    {
	width += SHORT(hu_font['0' + n % 10 - HU_FONTSTART]->width);
	n /= 10;
    } while (n > 0);

    return width;
}

// A number centred on x, in as many digits as it needs: in the big digits,
// or, when small, in the HUD font (centred on the big digits' height).
static void WI_drawNumCentred(int x, int y, int n, boolean small)
{
    if (!small)
    {
	int t = abs(n), digits = 1;

	while (t >= 10)
	{
	    t /= 10;
	    digits++;
	}

	WI_drawNum(x + digits * SHORT(num[0]->width) / 2, y, n, -1);
	return;
    }

    y += (SHORT(num[0]->height) - SHORT(hu_font['0' - HU_FONTSTART]->height)) / 2;
    WI_drawSmallNum(x + WI_smallNumWidth(n) / 2, y, n);
}

// The face on a player's portrait: the face of the player's skin (the
// dead one atop the deathmatch tally), or the game's own; its translation.
static patch_t *WI_facePatch(int playernum, boolean dead, byte **translation)
{
    patch_t *patch = ST_SkinFacePatch(playernum, dead, translation);

    if (patch == NULL)
    {
	*translation = NULL;
	patch = dead ? bstar : star;
    }

    return patch;
}

// The face on a portrait at x, y (up to four players).
static void WI_drawFace(int x, int y, int playernum, boolean dead)
{
    patch_t *const patch = WI_facePatch(playernum, dead, &dp_translation);

    V_DrawPatch(x, y, patch);
    dp_translation = NULL;
}

// A player's portrait cut to a box of w by h at x, y (see
// ST_DrawFaceBox()): the part of it from cx, cy, the background's border on
// the sides given; the face on it for the players shown as "you" (all the
// local players).
static void WI_drawPortrait(int x, int y, int w, int h, int cx, int cy,
                            int playernum, boolean dead, int borders)
{
    byte *translation = NULL;
    patch_t *const face = WI_IsMe(playernum)
                        ? WI_facePatch(playernum, dead, &translation) : NULL;

    ST_DrawFaceBox(x, y, w, h, cx, cy, p[playernum], face, translation, 0,
                   borders);
}

// The tallies of five to eight players: the portraits cut to fit, the
// numbers in the big digits up to six players (the deathmatch table's
// frags of two digits in the HUD font where too wide), in the HUD font
// beyond.
#define WI_FULLPORTRAITS 8

// The portraits of five to eight players: down the left, the height of the
// box (its middle part, border all round) and of a row, and the top row
// in deathmatch (in co-op the top row is under the titles)
static const int wi_rowh[4] = { 25, 20, 15, 15 };
static const int wi_rowdy[4] = { 26, 21, 18, 15 };
static const int wi_dmtop[4] = { 70, 74, 76, 76 };
// the deathmatch table's victims, across the top: the width of the box
// (five and six players: its middle part, border all round; seven and
// eight: its left part, no border on the right, the face so far from the
// left) and of a column
static const int wi_colw[4] = { 33, 26, 20, 18 };
static const int wi_coldx[4] = { 35, 28, 23, 20 };
static const int wi_colfacex[4] = { 0, 0, 4, 3 };

// A row's portrait down the left: its middle part (rows of the face around
// its eyes), the border all round.
static void WI_drawRowPortrait(int x, int y, int h, int playernum)
{
    const int bw = SHORT(p[playernum]->width);
    const int bh = SHORT(p[playernum]->height);

    h = MIN(h, bh);
    WI_drawPortrait(x, y, bw, h, 0, MAX(0, (bh - h - 1) / 2), playernum,
                    false, FACEBOX_BORDERS);
}

static void WI_drawDeathmatchStats8(void)
{
    const int n = WI_NumPlayers();
    const int k = BETWEEN(5, 8, n) - 5;
    const int bw = SHORT(p[0]->width);
    const int bh = SHORT(p[0]->height);
    const int colw = MIN(wi_colw[k], bw);
    const int dx = wi_coldx[k];
    const int rowh = MIN(wi_rowh[k], bh);
    const int dy = wi_rowdy[k];
    const int top = wi_dmtop[k];
    const int numw = SHORT(num[0]->width);
    const int numh = SHORT(num[0]->height);
    // the victims between their label and the total label
    const int middle = (DM_VICTIMSX + SHORT(victims->width)
                        + DM_TOTALSX - SHORT(total->width) / 2) / 2;
    const int x0 = middle - (dx * (n - 1) + colw) / 2;
    // the frags in the HUD font with seven players or more
    const boolean small = n > 6;
    int i, j, x, y;

    // the victims across the top (their dead faces)
    for (i = 0, x = x0; i < MAXPLAYERS; i++)
    {
	byte *translation = NULL;
	int cx;

	if (!playeringame[i])
	    continue;

	if (wi_colfacex[k] > 0)
	{
	    // the left part, the face so far from the left
	    const patch_t *const face = WI_facePatch(i, true, &translation);

	    cx = MAX(0, -SHORT(face->leftoffset) - wi_colfacex[k]);
	    WI_drawPortrait(x, DM_MATRIXY - WI_SPACINGY, colw, bh, cx, 0, i,
	                    true, FACEBOX_LEFT | FACEBOX_TOP | FACEBOX_BOTTOM);
	}
	else
	{
	    // the middle part
	    cx = (bw - colw) / 2;
	    WI_drawPortrait(x, DM_MATRIXY - WI_SPACINGY, colw, bh, cx, 0, i,
	                    true, FACEBOX_BORDERS);
	}

	x += dx;
    }

    // the killers down the left, their frags across, their totals
    for (i = 0, y = top; i < MAXPLAYERS; i++)
    {
	const int numy = y + rowh / 2 - numh / 2;

	if (!playeringame[i])
	    continue;

	WI_drawRowPortrait(DM_MATRIXX - bw / 2, y, rowh, i);

	for (j = 0, x = x0 + colw / 2; j < MAXPLAYERS; j++)
	{
	    if (playeringame[j])
	    {
		const int frags = dm_frags[i][j];
		const int digits = abs(frags) >= 10 ? 2 : 1;

		// a number too wide for the column in the HUD font
		WI_drawNumCentred(x, numy, frags,
		                  small || digits * numw > dx - 2);
		x += dx;
	    }
	}

	WI_drawNum(DM_TOTALSX + numw, numy, dm_totals[i], 2);
	y += dy;
    }
}

//
// More than eight players: a list of the players (the names of their
// skins, or "PLAYER 1"...) with their numbers, in the HUD font and in the
// players' colors, under the map's name.
//

// The list's top row (its column labels), deathmatch and co-op: in the
// room of "Finished!" and under it
#define WI_LISTDMTOP 21
#define WI_LISTNGTOP 37

// The list's name column, and the right ends of its number columns.
#define WI_LISTDMNAMEX 64
static const int wi_listdmx[2] = { 216, 256 };
#define WI_LISTNGNAMEX 32
static const int wi_listngx[4] = { 160, 200, 240, 280 };

// Text in the HUD font, from x, not past maxx (a character that would
// cross it is left out, with the rest); returns where it ends.
static int WI_drawText(int x, int y, int maxx, const char *text)
{
    for (; *text != '\0'; text++)
    {
	const int c = toupper((unsigned char) *text) - HU_FONTSTART;
	patch_t *patch;

	if (c < 0 || c >= HU_FONTSIZE || *text == ' ')
	{
	    x += 4;
	    continue;
	}

	patch = hu_font[c];

	if (x + SHORT(patch->width) > maxx)
	    break;

	V_DrawPatch(x, y, patch);
	x += SHORT(patch->width);
    }

    return x;
}

static int WI_textWidth(const char *text)
{
    int w = 0;

    for (; *text != '\0'; text++)
    {
	const int c = toupper((unsigned char) *text) - HU_FONTSTART;

	w += (c < 0 || c >= HU_FONTSIZE || *text == ' ')
	   ? 4 : SHORT(hu_font[c]->width);
    }

    return w;
}

// The name of a player in the list: their skin's, or "PLAYER 1"...
static void WI_playerName(int playernum, char *buf, size_t size)
{
    const char *const skin = R_PlayerSkinName(playernum);

    if (skin != NULL && skin[0] != '\0')
	M_StringCopy(buf, skin, size);
    else
	M_snprintf(buf, size, "PLAYER %d", playernum + 1);

    M_ForceUppercase(buf);
}

// The list's rows: their height, down to the bottom of the screen, under
// the labels at top.
static int WI_listRowHeight(int top, int n)
{
    const int fonth = SHORT(hu_font['0' - HU_FONTSTART]->height);

    return MAX(fonth + 1, MIN(fonth + 5, (ORIGHEIGHT - 2 - top) / (n + 1)));
}

// A player's row: the name up to the first number column (a gap before
// it), in the player's color.
static void WI_drawListName(int playernum, int x, int y, int maxx)
{
    char name[32];

    WI_playerName(playernum, name, sizeof(name));
    dp_translation = D_SplitPlayerColors(playernum);
    WI_drawText(x, y, maxx, name);
    dp_translation = NULL;
}

// A column's label, at the right end of the column.
static void WI_drawListLabel(int right, int y, const char *label)
{
    WI_drawText(right - WI_textWidth(label), y, ORIGWIDTH, label);
}

// The number of the players in game, in the order of the list: by score
// (the highest first), then by the second score (the lowest first in
// deathmatch: deaths; the highest in co-op), then by player.
static int wi_score[MAXPLAYERS], wi_score2[MAXPLAYERS];
static boolean wi_score2low;

static int WI_compareListRows(const void *a, const void *b)
{
    const int i = *(const int *) a, j = *(const int *) b;

    if (wi_score[i] != wi_score[j])
	return wi_score[j] - wi_score[i];

    if (wi_score2[i] != wi_score2[j])
	return wi_score2low ? wi_score2[i] - wi_score2[j]
	                    : wi_score2[j] - wi_score2[i];

    return i - j;
}

static int WI_listOrder(int *order)
{
    int i, n = 0;

    for (i = 0; i < MAXPLAYERS; i++)
    {
	if (playeringame[i])
	    order[n++] = i;
    }

    qsort(order, n, sizeof(*order), WI_compareListRows);

    return n;
}

// Deathmatch: the frags (K.: the other players killed, less the player's
// own deaths, as Doom's total) and the deaths (D.: by any player, the
// player included, or by the world), as the table counts them, the players
// in the order of their final frags (and fewest deaths).
static void WI_drawDeathmatchList(void)
{
    const int lineh = WI_listRowHeight(WI_LISTDMTOP, WI_NumPlayers());
    int order[MAXPLAYERS];
    int i, j, n, y;

    for (i = 0; i < MAXPLAYERS; i++)
    {
	if (!playeringame[i])
	    continue;

	wi_score[i] = WI_fragSum(i);
	wi_score2[i] = 0;

	for (j = 0; j < MAXPLAYERS; j++)
	{
	    if (playeringame[j])
		wi_score2[i] += plrs[j].frags[i];
	}
    }

    wi_score2low = true;
    n = WI_listOrder(order);

    WI_drawListLabel(wi_listdmx[0], WI_LISTDMTOP, "K.");
    WI_drawListLabel(wi_listdmx[1], WI_LISTDMTOP, "D.");

    for (i = 0, y = WI_LISTDMTOP + lineh; i < n; i++, y += lineh)
    {
	const int pl = order[i];
	int kills = 0, deaths = 0;

	for (j = 0; j < MAXPLAYERS; j++)
	{
	    if (!playeringame[j])
		continue;

	    kills += j == pl ? -dm_frags[pl][j] : dm_frags[pl][j];
	    deaths += dm_frags[j][pl];
	}

	WI_drawListName(pl, WI_LISTDMNAMEX, y,
	                wi_listdmx[0] - WI_smallNumWidth(-99) - 4);
	dp_translation = D_SplitPlayerColors(pl);
	WI_drawSmallNum(wi_listdmx[0], y, kills);
	WI_drawSmallNum(wi_listdmx[1], y, deaths);
	dp_translation = NULL;
    }
}
#endif

void WI_drawDeathmatchStats(void)
{

    int		i;
    int		j;
    int		x;
    int		y;
    int		w;

    WI_slamBackground();
    
    // draw animated background
    WI_drawAnimatedBack(); 
    WI_drawLF();

#ifdef __LIBRETRO__
    if (WI_NumPlayers() > WI_FULLPORTRAITS)
    {
	WI_drawDeathmatchList();
	return;
    }
#endif

    // draw stat titles (top line)
    V_DrawPatch(DM_TOTALSX-SHORT(total->width)/2,
		DM_MATRIXY-WI_SPACINGY+10,
		total);
    
    V_DrawPatch(DM_KILLERSX, DM_KILLERSY, killers);
    V_DrawPatch(DM_VICTIMSX, DM_VICTIMSY, victims);

#ifdef __LIBRETRO__
    if (WI_NumPlayers() > VANILLA_MAXPLAYERS)
    {
	WI_drawDeathmatchStats8();
	return;
    }
#endif

    // draw P?
    x = DM_MATRIXX + DM_SPACINGX;
    y = DM_MATRIXY;

    for (i=0 ; i<MAXPLAYERS ; i++)
    {
	if (playeringame[i])
	{
	    V_DrawPatch(x-SHORT(p[i]->width)/2,
			DM_MATRIXY - WI_SPACINGY,
			p[i]);
	    
	    V_DrawPatch(DM_MATRIXX-SHORT(p[i]->width)/2,
			y,
			p[i]);

	    if (WI_IsMe(i))
	    {
#ifdef __LIBRETRO__
		// [AYCDoom] the faces of the players' skins
		WI_drawFace(x-SHORT(p[i]->width)/2, DM_MATRIXY - WI_SPACINGY,
		            i, true);
		WI_drawFace(DM_MATRIXX-SHORT(p[i]->width)/2, y, i, false);
#else
		V_DrawPatch(x-SHORT(p[i]->width)/2,
			    DM_MATRIXY - WI_SPACINGY,
			    bstar);

		V_DrawPatch(DM_MATRIXX-SHORT(p[i]->width)/2,
			    y,
			    star);
#endif
	    }
	}
	else
	{
	    // V_DrawPatch(x-SHORT(bp[i]->width)/2,
	    //   DM_MATRIXY - WI_SPACINGY, bp[i]);
	    // V_DrawPatch(DM_MATRIXX-SHORT(bp[i]->width)/2,
	    //   y, bp[i]);
	}
	x += DM_SPACINGX;
	y += WI_SPACINGY;
    }

    // draw stats
    y = DM_MATRIXY+10;
    w = SHORT(num[0]->width);

    for (i=0 ; i<MAXPLAYERS ; i++)
    {
	x = DM_MATRIXX + DM_SPACINGX;

	if (playeringame[i])
	{
	    for (j=0 ; j<MAXPLAYERS ; j++)
	    {
		if (playeringame[j])
		    WI_drawNum(x+w, y, dm_frags[i][j], 2);

		x += DM_SPACINGX;
	    }
	    WI_drawNum(DM_TOTALSX+w, y, dm_totals[i], 2);
	}
	y += WI_SPACINGY;
    }
}

static int	cnt_frags[MAXPLAYERS];
static int	dofrags;
static int	ng_state;

void WI_initNetgameStats(void)
{

    int i;

    state = StatCount;
    acceleratestage = 0;
    ng_state = 1;

    cnt_pause = TICRATE;

    for (i=0 ; i<MAXPLAYERS ; i++)
    {
	if (!playeringame[i])
	    continue;

	cnt_kills[i] = cnt_items[i] = cnt_secret[i] = cnt_frags[i] = 0;

	dofrags += WI_fragSum(i);
    }

    dofrags = !!dofrags;

    WI_initAnimatedBack(true);
}



void WI_updateNetgameStats(void)
{

    int		i;
    int		fsum;
    
    boolean	stillticking;

    WI_updateAnimatedBack();

    if (acceleratestage && ng_state != 10)
    {
	acceleratestage = 0;

	for (i=0 ; i<MAXPLAYERS ; i++)
	{
	    if (!playeringame[i])
		continue;

	    cnt_kills[i] = (plrs[i].skills * 100) / wbs->maxkills;
	    cnt_items[i] = (plrs[i].sitems * 100) / wbs->maxitems;
	    cnt_secret[i] = (plrs[i].ssecret * 100) / wbs->maxsecret;

	    if (dofrags)
		cnt_frags[i] = WI_fragSum(i);
	}
	S_StartSoundOptional(0, sfx_inttot, sfx_barexp); // [NS] Optional inter sounds.
	ng_state = 10;
    }

    if (ng_state == 2)
    {
	if (!(bcnt&3))
	    S_StartSoundOptional(0, sfx_inttic, sfx_pistol); // [NS] Optional inter sounds.

	stillticking = false;

	for (i=0 ; i<MAXPLAYERS ; i++)
	{
	    if (!playeringame[i])
		continue;

	    cnt_kills[i] += 2;

	    if (cnt_kills[i] >= (plrs[i].skills * 100) / wbs->maxkills)
		cnt_kills[i] = (plrs[i].skills * 100) / wbs->maxkills;
	    else
		stillticking = true;
	}
	
	if (!stillticking)
	{
	    S_StartSoundOptional(0, sfx_inttot, sfx_barexp); // [NS] Optional inter sounds.
	    ng_state++;
	}
    }
    else if (ng_state == 4)
    {
	if (!(bcnt&3))
	    S_StartSoundOptional(0, sfx_inttic, sfx_pistol); // [NS] Optional inter sounds.

	stillticking = false;

	for (i=0 ; i<MAXPLAYERS ; i++)
	{
	    if (!playeringame[i])
		continue;

	    cnt_items[i] += 2;
	    if (cnt_items[i] >= (plrs[i].sitems * 100) / wbs->maxitems)
		cnt_items[i] = (plrs[i].sitems * 100) / wbs->maxitems;
	    else
		stillticking = true;
	}
	if (!stillticking)
	{
	    S_StartSoundOptional(0, sfx_inttot, sfx_barexp); // [NS] Optional inter sounds.
	    ng_state++;
	}
    }
    else if (ng_state == 6)
    {
	if (!(bcnt&3))
	    S_StartSoundOptional(0, sfx_inttic, sfx_pistol); // [NS] Optional inter sounds.

	stillticking = false;

	for (i=0 ; i<MAXPLAYERS ; i++)
	{
	    if (!playeringame[i])
		continue;

	    cnt_secret[i] += 2;

	    if (cnt_secret[i] >= (plrs[i].ssecret * 100) / wbs->maxsecret)
		cnt_secret[i] = (plrs[i].ssecret * 100) / wbs->maxsecret;
	    else
		stillticking = true;
	}
	
	if (!stillticking)
	{
	    S_StartSoundOptional(0, sfx_inttot, sfx_barexp); // [NS] Optional inter sounds.
	    ng_state += 1 + 2*!dofrags;
	}
    }
    else if (ng_state == 8)
    {
	if (!(bcnt&3))
	    S_StartSoundOptional(0, sfx_inttic, sfx_pistol); // [NS] Optional inter sounds.

	stillticking = false;

	for (i=0 ; i<MAXPLAYERS ; i++)
	{
	    if (!playeringame[i])
		continue;

	    cnt_frags[i] += 1;

	    if (cnt_frags[i] >= (fsum = WI_fragSum(i)))
		cnt_frags[i] = fsum;
	    else
		stillticking = true;
	}
	
	if (!stillticking)
	{
	    S_StartSoundOptional(0, sfx_intnet, sfx_pldeth); // [NS] Optional inter sounds.
	    ng_state++;
	}
    }
    else if (ng_state == 10)
    {
	if (acceleratestage)
	{
	    S_StartSoundOptional(0, sfx_intnex, sfx_sgcock); // [NS] Optional inter sounds.
	    if (WI_ShowsNextLoc())
		WI_initShowNextLoc();
	    else
		WI_initNoState();
	}
    }
    else if (ng_state & 1)
    {
	if (!--cnt_pause)
	{
	    ng_state++;
	    cnt_pause = TICRATE;
	}
    }
}



#ifdef __LIBRETRO__
static void WI_drawSmallPercent(int x, int y, int n)
{
    patch_t *const percent = hu_font['%' - HU_FONTSTART];

    if (n < 0)
	return;

    x -= SHORT(percent->width);
    V_DrawPatch(x, y, percent);
    WI_drawSmallNum(x, y, n);
}

// Co-op: kills (K.), items (I.) and secrets (S.) as Doom's tally counts
// them, frags (F.), the players in the order of their final kills (then
// items, secrets).
static void WI_drawNetgameList(void)
{
    const int lineh = WI_listRowHeight(WI_LISTNGTOP, WI_NumPlayers());
    int order[MAXPLAYERS];
    int i, n, y;

    for (i = 0; i < MAXPLAYERS; i++)
    {
	if (!playeringame[i])
	    continue;

	wi_score[i] = (plrs[i].skills * 100) / wbs->maxkills;
	wi_score2[i] = ((plrs[i].sitems * 100) / wbs->maxitems) * 1000
	             + (plrs[i].ssecret * 100) / wbs->maxsecret;
    }

    wi_score2low = false;
    n = WI_listOrder(order);

    WI_drawListLabel(wi_listngx[0], WI_LISTNGTOP, "K.");
    WI_drawListLabel(wi_listngx[1], WI_LISTNGTOP, "I.");
    WI_drawListLabel(wi_listngx[2], WI_LISTNGTOP, "S.");
    WI_drawListLabel(wi_listngx[3], WI_LISTNGTOP, "F.");

    for (i = 0, y = WI_LISTNGTOP + lineh; i < n; i++, y += lineh)
    {
	const int pl = order[i];

	WI_drawListName(pl, WI_LISTNGNAMEX, y,
	                wi_listngx[0] - WI_textWidth("100%") - 4);
	dp_translation = D_SplitPlayerColors(pl);
	WI_drawSmallPercent(wi_listngx[0], y, cnt_kills[pl]);
	WI_drawSmallPercent(wi_listngx[1], y, cnt_items[pl]);
	WI_drawSmallPercent(wi_listngx[2], y, cnt_secret[pl]);
	WI_drawSmallNum(wi_listngx[3], y, cnt_frags[pl]);
	dp_translation = NULL;
    }
}

// Five to eight players: the portraits cut to the rows' height (see
// WI_drawDeathmatchStats8()), the numbers in the big digits up to six
// players, in the HUD font beyond.
static void WI_drawNetgameStats8(int top)
{
    const int n = WI_NumPlayers();
    const int k = BETWEEN(5, 8, n) - 5;
    const int rowh = MIN(wi_rowh[k], SHORT(p[0]->height));
    const int dy = wi_rowdy[k];
    const boolean small = n > 6;
    const int numh = small ? SHORT(hu_font['0' - HU_FONTSTART]->height)
                           : SHORT(num[0]->height);
    const int pwidth = SHORT(percent->width);
    int i, x, y;

    for (i = 0, y = top; i < MAXPLAYERS; i++)
    {
	const int numy = y + rowh / 2 - numh / 2;

	if (!playeringame[i])
	    continue;

	WI_drawRowPortrait(NG_STATSX - SHORT(p[i]->width), y, rowh, i);
	x = NG_STATSX + NG_SPACINGX;

	if (small)
	{
	    WI_drawSmallPercent(x, numy, cnt_kills[i]);	x += NG_SPACINGX;
	    WI_drawSmallPercent(x, numy, cnt_items[i]);	x += NG_SPACINGX;
	    WI_drawSmallPercent(x, numy, cnt_secret[i]);	x += NG_SPACINGX;

	    if (dofrags)
		WI_drawSmallNum(x, numy, cnt_frags[i]);
	}
	else
	{
	    WI_drawPercent(x-pwidth, numy, cnt_kills[i]);	x += NG_SPACINGX;
	    WI_drawPercent(x-pwidth, numy, cnt_items[i]);	x += NG_SPACINGX;
	    WI_drawPercent(x-pwidth, numy, cnt_secret[i]);	x += NG_SPACINGX;

	    if (dofrags)
		WI_drawNum(x, numy, cnt_frags[i], -1);
	}

	y += dy;
    }
}
#endif

void WI_drawNetgameStats(void)
{
    int		i;
    int		x;
    int		y;
    int		pwidth = SHORT(percent->width);

    WI_slamBackground();
    
    // draw animated background
    WI_drawAnimatedBack(); 

    WI_drawLF();

#ifdef __LIBRETRO__
    if (WI_NumPlayers() > WI_FULLPORTRAITS)
    {
	WI_drawNetgameList();
	return;
    }
#endif

    // draw stat titles (top line)
    V_DrawPatch(NG_STATSX+NG_SPACINGX-SHORT(kills->width),
		NG_STATSY, kills);

    V_DrawPatch(NG_STATSX+2*NG_SPACINGX-SHORT(items->width),
		NG_STATSY, items);

    V_DrawPatch(NG_STATSX+3*NG_SPACINGX-SHORT(secret->width),
		NG_STATSY, secret);
    
    if (dofrags)
	V_DrawPatch(NG_STATSX+4*NG_SPACINGX-SHORT(frags->width),
		    NG_STATSY, frags);

    // draw stats
    y = NG_STATSY + SHORT(kills->height);

#ifdef __LIBRETRO__
    if (WI_NumPlayers() > VANILLA_MAXPLAYERS)
    {
	WI_drawNetgameStats8(y);
	return;
    }
#endif

    for (i=0 ; i<MAXPLAYERS ; i++)
    {
	if (!playeringame[i])
	    continue;

	x = NG_STATSX;
	V_DrawPatch(x-SHORT(p[i]->width), y, p[i]);

	if (WI_IsMe(i))
#ifdef __LIBRETRO__
	    // [AYCDoom] the face of the player's skin
	    WI_drawFace(x-SHORT(p[i]->width), y, i, false);
#else
	    V_DrawPatch(x-SHORT(p[i]->width), y, star);
#endif

	x += NG_SPACINGX;
	WI_drawPercent(x-pwidth, y+10, cnt_kills[i]);	x += NG_SPACINGX;
	WI_drawPercent(x-pwidth, y+10, cnt_items[i]);	x += NG_SPACINGX;
	WI_drawPercent(x-pwidth, y+10, cnt_secret[i]);	x += NG_SPACINGX;

	if (dofrags)
	    WI_drawNum(x, y+10, cnt_frags[i], -1);

	y += WI_SPACINGY;
    }

}

static int	sp_state;

void WI_initStats(void)
{
    state = StatCount;
    acceleratestage = 0;
    sp_state = 1;
    cnt_kills[0] = cnt_items[0] = cnt_secret[0] = -1;
    cnt_time = cnt_par = -1;
    cnt_pause = TICRATE;

    WI_initAnimatedBack(true);
}

void WI_updateStats(void)
{

    WI_updateAnimatedBack();

    if (acceleratestage && sp_state != 10)
    {
	acceleratestage = 0;
	cnt_kills[0] = (plrs[me].skills * 100) / wbs->maxkills;
	cnt_items[0] = (plrs[me].sitems * 100) / wbs->maxitems;
	cnt_secret[0] = (plrs[me].ssecret * 100) / wbs->maxsecret;
	cnt_time = plrs[me].stime / TICRATE;
	cnt_par = wbs->partime / TICRATE;
	S_StartSoundOptional(0, sfx_inttot, sfx_barexp); // [NS] Optional inter sounds.
	sp_state = 10;
    }

    if (sp_state == 2)
    {
	cnt_kills[0] += 2;

	if (!(bcnt&3))
	    S_StartSoundOptional(0, sfx_inttic, sfx_pistol); // [NS] Optional inter sounds.

	if (cnt_kills[0] >= (plrs[me].skills * 100) / wbs->maxkills)
	{
	    cnt_kills[0] = (plrs[me].skills * 100) / wbs->maxkills;
	    S_StartSoundOptional(0, sfx_inttot, sfx_barexp); // [NS] Optional inter sounds.
	    sp_state++;
	}
    }
    else if (sp_state == 4)
    {
	cnt_items[0] += 2;

	if (!(bcnt&3))
	    S_StartSoundOptional(0, sfx_inttic, sfx_pistol); // [NS] Optional inter sounds.

	if (cnt_items[0] >= (plrs[me].sitems * 100) / wbs->maxitems)
	{
	    cnt_items[0] = (plrs[me].sitems * 100) / wbs->maxitems;
	    S_StartSoundOptional(0, sfx_inttot, sfx_barexp); // [NS] Optional inter sounds.
	    sp_state++;
	}
    }
    else if (sp_state == 6)
    {
	cnt_secret[0] += 2;

	if (!(bcnt&3))
	    S_StartSoundOptional(0, sfx_inttic, sfx_pistol); // [NS] Optional inter sounds.

	if (cnt_secret[0] >= (plrs[me].ssecret * 100) / wbs->maxsecret)
	{
	    cnt_secret[0] = (plrs[me].ssecret * 100) / wbs->maxsecret;
	    S_StartSoundOptional(0, sfx_inttot, sfx_barexp); // [NS] Optional inter sounds.
	    sp_state++;
	}
    }

    else if (sp_state == 8)
    {
	if (!(bcnt&3))
	    S_StartSoundOptional(0, sfx_inttic, sfx_pistol); // [NS] Optional inter sounds.

	cnt_time += 3;

	if (cnt_time >= plrs[me].stime / TICRATE)
	    cnt_time = plrs[me].stime / TICRATE;

	cnt_par += 3;

	if (cnt_par >= wbs->partime / TICRATE)
	{
	    cnt_par = wbs->partime / TICRATE;

	    if (cnt_time >= plrs[me].stime / TICRATE)
	    {
		S_StartSoundOptional(0, sfx_inttot, sfx_barexp); // [NS] Optional inter sounds.
		sp_state++;
	    }
	}
    }
    else if (sp_state == 10)
    {
	if (acceleratestage)
	{
	    S_StartSoundOptional(0, sfx_intnex, sfx_sgcock); // [NS] Optional inter sounds.

	    if (WI_ShowsNextLoc())
		WI_initShowNextLoc();
	    else
		WI_initNoState();
	}
    }
    else if (sp_state & 1)
    {
	if (!--cnt_pause)
	{
	    sp_state++;
	    cnt_pause = TICRATE;
	}
    }

}

// [crispy] conditionally draw par times on intermission screen
static boolean WI_drawParTime (void)
{
	extern lumpinfo_t *maplumpinfo;

	boolean result = true;

	// [crispy] PWADs have no par times (including The Master Levels)
	if (!W_IsIWADLump(maplumpinfo))
	{
		result = false;
	}

	if (gamemode == commercial)
	{
		// [crispy] IWAD: Final Doom has no par times
		if (gamemission == pack_tnt || gamemission == pack_plut)
		{
			result = false;
		}

		// [crispy] PWAD: NRFTL has par times
		if (gamemission == pack_nerve)
		{
			result = true;
		}

		// [crispy] IWAD/PWAD: BEX patch provided par times
		if (bex_cpars[wbs->last])
		{
			result = true;
		}
	}
	else
	{
		// [crispy] IWAD: Episode 4 has no par times
		// (but we have for singleplayer games)
		if (wbs->epsd == 3 && !crispy->singleplayer)
		{
			result = false;
		}

		// [crispy] IWAD/PWAD: BEX patch provided par times for Episode 4
		// (disguised as par times for Doom II MAP02 to MAP10)
		if (wbs->epsd == 3 && bex_cpars[wbs->last + 1])
		{
			result = true;
		}

		// [crispy] IWAD/PWAD: BEX patch provided par times for Episodes 1-4
		if (wbs->epsd <= 3 && bex_pars[wbs->epsd + 1][wbs->last + 1])
		{
			result = true;
		}

		// [crispy] PWAD: par times for Sigil
		if (wbs->epsd == 4 || wbs->epsd == 5)
		{
			result = true;
		}
	}

	return result;
}

void WI_drawStats(void)
{
    // line height
    int lh;	

    lh = (3*SHORT(num[0]->height))/2;

    WI_slamBackground();

    // draw animated background
    WI_drawAnimatedBack();
    
    WI_drawLF();

    V_DrawPatch(SP_STATSX, SP_STATSY, kills);
    WI_drawPercent(ORIGWIDTH - SP_STATSX, SP_STATSY, cnt_kills[0]);

    V_DrawPatch(SP_STATSX, SP_STATSY+lh, items);
    WI_drawPercent(ORIGWIDTH - SP_STATSX, SP_STATSY+lh, cnt_items[0]);

    V_DrawPatch(SP_STATSX, SP_STATSY+2*lh, sp_secret);
    WI_drawPercent(ORIGWIDTH - SP_STATSX, SP_STATSY+2*lh, cnt_secret[0]);

    V_DrawPatch(SP_TIMEX, SP_TIMEY, timepatch);
    WI_drawTime(ORIGWIDTH/2 - SP_TIMEX, SP_TIMEY, cnt_time, true);

    // [crispy] conditionally draw par times on intermission screen
    if (WI_drawParTime())
    {
        V_DrawPatch(ORIGWIDTH/2 + SP_TIMEX, SP_TIMEY, par);
        WI_drawTime(ORIGWIDTH - SP_TIMEX, SP_TIMEY, cnt_par, true);
    }

    // [crispy] draw total time after level time and par time
    if (sp_state > 8)
    {
	const int ttime = wbs->totaltimes / TICRATE;
	const boolean wide = (ttime > 61*59) || (SP_TIMEX + SHORT(total->width) >= ORIGWIDTH/4);

	V_DrawPatch(SP_TIMEX, SP_TIMEY + 16, total);
	// [crispy] choose x-position depending on width of time string
	WI_drawTime((wide ? ORIGWIDTH : ORIGWIDTH/2) - SP_TIMEX, SP_TIMEY + 16, ttime, false);
    }

    // [crispy] exit early from the tally screen after ExM8
    if (sp_state == 10 && ((gamemode != commercial && gamemap == 8) || (gameversion == exe_chex && gamemap == 5)))
    {
	acceleratestage = 1;
    }

    // [crispy] demo timer widget
    if ((demoplayback && (crispy->demotimer & DEMOTIMER_PLAYBACK)) ||
        (demorecording && (crispy->demotimer & DEMOTIMER_RECORD)))
    {
	ST_DrawDemoTimer(leveltime);
    }

    // [crispy] demo progress bar
    if (demoplayback && crispy->demobar)
    {
	extern void HU_DemoProgressBar (void);

	HU_DemoProgressBar();
    }
}

void WI_checkForAccelerate(void)
{
    int   i;
    player_t  *player;

    // check for button presses to skip delays
    for (i=0, player = players ; i<MAXPLAYERS ; i++, player++)
    {
	if (playeringame[i])
	{
	    if (player->cmd.buttons & BT_ATTACK)
	    {
		if (!player->attackdown)
		    acceleratestage = 1;
		player->attackdown = true;
	    }
	    else
		player->attackdown = false;
	    if (player->cmd.buttons & BT_USE)
	    {
		if (!player->usedown)
		    acceleratestage = 1;
		player->usedown = true;
	    }
	    else
		player->usedown = false;
	}
    }
}



// Updates stuff each tick
void WI_Ticker(void)
{
    // counter for general background animation
    bcnt++;  

    if (bcnt == 1)
    {
	// intermission music
  	if ( gamemode == commercial )
	  S_ChangeMusic(mus_dm2int, true);
	// [crispy] Sigil
	else if (crispy->haved1e5 && wbs->epsd == 4 && W_CheckNumForName(DEH_String("D_SIGINT")) != -1)
	  S_ChangeMusic(mus_sigint, true);
	// [crispy] Sigil II
	else if (crispy->haved1e6 && wbs->epsd == 5 && W_CheckNumForName(DEH_String("D_SG2INT")) != -1)
	  S_ChangeMusic(mus_sg2int, true);
	else
	  S_ChangeMusic(mus_inter, true); 
    }

    WI_checkForAccelerate();

    switch (state)
    {
      case StatCount:
	if (deathmatch) WI_updateDeathmatchStats();
	else if (netgame) WI_updateNetgameStats();
	else WI_updateStats();
	break;
	
      case ShowNextLoc:
	WI_updateShowNextLoc();
	break;
	
      case NoState:
	WI_updateNoState();
	break;
    }

}

typedef void (*load_callback_t)(const char *lumpname, patch_t **variable);

// Common load/unload function.  Iterates over all the graphics
// lumps to be loaded/unloaded into memory.

static void WI_loadUnloadData(load_callback_t callback)
{
    int i, j;
    char name[9];
    anim_t *a;

    if (gamemode == commercial)
    {
	for (i=0 ; i<NUMCMAPS ; i++)
	{
	    DEH_snprintf(name, 9, "CWILV%2.2d", i);
	    // [crispy] NRFTL / The Master Levels
	    if (crispy->havenerve && wbs->epsd == 1 && i < 9) // [crispy] gamemission == pack_nerve
	    {
		name[0] = 'N';
	    }
	    if (crispy->havemaster && crispy->havemaster != (char *)-1 && wbs->epsd == 2 && i < 21) // [crispy] gamemission == pack_master
	    {
		name[0] = 'M';
	    }
            callback(name, &lnames[i]);
	}
    }
    else
    {
	for (i=0 ; i<NUMMAPS ; i++)
	{
	    DEH_snprintf(name, 9, "WILV%d%d", wbs->epsd, i);
            callback(name, &lnames[i]);
	}
	// [crispy] special-casing for E1M10 "Sewers" support
	if (crispy->havee1m10)
	{
	    DEH_snprintf(name, 9, "SEWERS");
	    callback(name, &lnames[i]);
	}

	// you are here
        callback(DEH_String("WIURH0"), &yah[0]);

	// you are here (alt.)
        callback(DEH_String("WIURH1"), &yah[1]);

	// splat
        callback(DEH_String("WISPLAT"), &splat[0]);

	if (wbs->epsd < 3)
	{
	    for (j=0;j<NUMANIMS[wbs->epsd];j++)
	    {
		a = &anims[wbs->epsd][j];
		for (i=0;i<a->nanims;i++)
		{
		    // MONDO HACK!
		    if (wbs->epsd != 1 || j != 8)
		    {
			// animations
			DEH_snprintf(name, 9, "WIA%d%.2d%.2d", wbs->epsd, j, i);
                        callback(name, &a->p[i]);
		    }
		    else
		    {
			// HACK ALERT!
			a->p[i] = anims[1][4].p[i];
		    }
		}
	    }
	}
    }

    // More hacks on minus sign.
    if (W_CheckNumForName(DEH_String("WIMINUS")) > 0)
        callback(DEH_String("WIMINUS"), &wiminus);
    else
        wiminus = NULL;

    for (i=0;i<10;i++)
    {
	 // numbers 0-9
	DEH_snprintf(name, 9, "WINUM%d", i);
        callback(name, &num[i]);
    }

    // percent sign
    callback(DEH_String("WIPCNT"), &percent);

    // "finished"
    callback(DEH_String("WIF"), &finished);

    // "entering"
    callback(DEH_String("WIENTER"), &entering);

    // "kills"
    callback(DEH_String("WIOSTK"), &kills);

    // "scrt"
    callback(DEH_String("WIOSTS"), &secret);

     // "secret"
    callback(DEH_String("WISCRT2"), &sp_secret);

    // french wad uses WIOBJ (?)
    if (W_CheckNumForName(DEH_String("WIOBJ")) >= 0)
    {
    	// "items"
    	if (netgame && !deathmatch)
            callback(DEH_String("WIOBJ"), &items);
    	else
            callback(DEH_String("WIOSTI"), &items);
    } else {
        callback(DEH_String("WIOSTI"), &items);
    }

    // "frgs"
    callback(DEH_String("WIFRGS"), &frags);

    // ":"
    callback(DEH_String("WICOLON"), &colon);

    // "time"
    callback(DEH_String("WITIME"), &timepatch);

    // "sucks"
    callback(DEH_String("WISUCKS"), &sucks);

    // "par"
    callback(DEH_String("WIPAR"), &par);

    // "killers" (vertical)
    callback(DEH_String("WIKILRS"), &killers);

    // "victims" (horiz)
    callback(DEH_String("WIVCTMS"), &victims);

    // "total"
    callback(DEH_String("WIMSTT"), &total);

    for (i=0 ; i<MAXPLAYERS ; i++)
    {
	// "1,2,3,4"
	DEH_snprintf(name, 9, "STPB%d", i);
#ifdef __LIBRETRO__
	// [AYCDoom] players 5 to 16: player 1's in their color, unless the
	// WAD has their own
	if (i >= VANILLA_MAXPLAYERS && W_CheckNumForName(name) < 0)
	    p[i] = R_PlayerColorPatch(DEH_String("STPB0"), i);
	else
#endif
        callback(name, &p[i]);

	// "1,2,3,4"
	DEH_snprintf(name, 9, "WIBP%d", i+1);
#ifdef __LIBRETRO__
	// [AYCDoom] not drawn; players 5 to 16 have none
	if (i >= VANILLA_MAXPLAYERS && W_CheckNumForName(name) < 0)
	    bp[i] = NULL;
	else
#endif
        callback(name, &bp[i]);
    }

    // Background image

    if (gamemode == commercial)
    {
        if (crispy->havenerve && wbs->epsd == 1 && W_CheckNumForName(DEH_String("NERVEINT")) != -1) // [crispy] gamemission == pack_nerve
        {
            M_StringCopy(name, DEH_String("NERVEINT"), sizeof(name));
        }
        else if (crispy->havemaster && wbs->epsd == 2 && W_CheckNumForName(DEH_String("MASTRINT")) != -1) // [crispy] gamemission == pack_master
        {
            M_StringCopy(name, DEH_String("MASTRINT"), sizeof(name));
        }
        else
        {
        M_StringCopy(name, DEH_String("INTERPIC"), sizeof(name));
        }
    }
    else if (gameversion >= exe_ultimate && wbs->epsd == 3)
    {
        M_StringCopy(name, DEH_String("INTERPIC"), sizeof(name));
    }
    else if (crispy->haved1e5 && wbs->epsd == 4 && W_CheckNumForName(DEH_String("SIGILINT")) != -1) // [crispy] Sigil
    {
        M_StringCopy(name, DEH_String("SIGILINT"), sizeof(name));
    }
    else if (crispy->haved1e6 && wbs->epsd == 5 && W_CheckNumForName(DEH_String("SIGILIN2")) != -1) // [crispy] Sigil
    {
        M_StringCopy(name, DEH_String("SIGILIN2"), sizeof(name));
    }
    else
    {
	DEH_snprintf(name, sizeof(name), "WIMAP%d", wbs->epsd);
    }

    // [crispy] if still in doubt, use INTERPIC
    if (W_CheckNumForName(name) == -1)
    {
        M_StringCopy(name, DEH_String("INTERPIC"), sizeof(name));
    }

    // Draw backdrop and save to a temporary buffer

    callback(name, &background);
}

static void WI_loadCallback(const char *name, patch_t **variable)
{
  // [crispy] prevent crashes with maps without map title graphics lump
  if (W_CheckNumForName(name) != -1)
    *variable = W_CacheLumpName(name, PU_STATIC);
  else
    *variable = NULL;
}

void WI_loadData(void)
{
    if (gamemode == commercial)
    {
	NUMCMAPS = (crispy->havemap33) ? 33 : 32;
	lnames = (patch_t **) Z_Malloc(sizeof(patch_t*) * NUMCMAPS,
				       PU_STATIC, NULL);
	num_lnames = NUMCMAPS;
    }
    else
    {
	// [crispy] support E1M10 "Sewers"
	int nummaps = crispy->havee1m10 ? NUMMAPS + 1 : NUMMAPS;
	lnames = (patch_t **) Z_Malloc(sizeof(patch_t*) * nummaps,
				       PU_STATIC, NULL);
	num_lnames = nummaps;
    }

    WI_loadUnloadData(WI_loadCallback);

    // These two graphics are special cased because we're sharing
    // them with the status bar code

    // your face
    star = W_CacheLumpName(DEH_String("STFST01"), PU_STATIC);

    // dead face
    bstar = W_CacheLumpName(DEH_String("STFDEAD0"), PU_STATIC);
}

static void WI_unloadCallback(const char *name, patch_t **variable)
{
    W_ReleaseLumpName(name);
    *variable = NULL;
}

void WI_unloadData(void)
{
    WI_loadUnloadData(WI_unloadCallback);

    // We do not free these lumps as they are shared with the status
    // bar code.
   
    // W_ReleaseLumpName("STFST01");
    // W_ReleaseLumpName("STFDEAD0");
}

void WI_Drawer (void)
{
    switch (state)
    {
      case StatCount:
	if (deathmatch)
	    WI_drawDeathmatchStats();
	else if (netgame)
	    WI_drawNetgameStats();
	else
	    WI_drawStats();
	break;
	
      case ShowNextLoc:
	WI_drawShowNextLoc();
	break;
	
      case NoState:
	WI_drawNoState();
	break;
    }
}


void WI_initVariables(wbstartstruct_t* wbstartstruct)
{

    wbs = wbstartstruct;

#ifdef __LIBRETRO__
    snl_commercial = false;
#endif

#ifdef RANGECHECKING
    if (gamemode != commercial)
    {
      if (gameversion >= exe_ultimate)
	RNGCHECK(wbs->epsd, 0, 3);
      else
	RNGCHECK(wbs->epsd, 0, 2);
    }
    else
    {
	RNGCHECK(wbs->last, 0, 8);
	RNGCHECK(wbs->next, 0, 8);
    }
    RNGCHECK(wbs->pnum, 0, MAXPLAYERS);
    RNGCHECK(wbs->pnum, 0, MAXPLAYERS);
#endif

    acceleratestage = 0;
    cnt = bcnt = 0;
    firstrefresh = 1;
    me = wbs->pnum;
    plrs = wbs->plyr;

    if (!wbs->maxkills)
	wbs->maxkills = 1;

    if (!wbs->maxitems)
	wbs->maxitems = 1;

    if (!wbs->maxsecret)
	wbs->maxsecret = 1;

    if ( gameversion < exe_ultimate )
      if (wbs->epsd > 2)
	wbs->epsd -= 3;
}

void WI_Start(wbstartstruct_t* wbstartstruct)
{
    WI_initVariables(wbstartstruct);
    WI_loadData();

    if (deathmatch)
	WI_initDeathmatchStats();
    else if (netgame)
	WI_initNetgameStats();
    else
	WI_initStats();
}
