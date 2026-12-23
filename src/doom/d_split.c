//
// AYCDoom - libretro port of Crispy Doom
//
// Splitscreen: the players of a local multiplayer game, or of a
// multiplayer demo, sharing one screen.
//
// Each player has a view of its own on the screen (two players: the screen
// split horizontally or vertically, the 2P Screen Layout core option;
// three: player 1 on the top half, players 2 and 3 on the quarters below;
// four: a quarter each; five to sixteen: a grid of views as near Doom's
// shape as can be), with a compact HUD made of the status bar's
// graphics, its own messages, crosshair, automap and palette (damage, item
// pickups, radiation suit). The views take turns at their places on the
// screen; the view tables are set up again when the next view has another
// size.
//
// A demo is only watched this way: its game runs as recorded.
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

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "am_map.h"
#include "d_split.h"
#include "deh_str.h"
#include "doomdef.h"
#include "doomstat.h"
#include "dstrings.h"
#include "hu_lib.h"
#include "hu_stuff.h"
#include "i_swap.h"
#include "i_video.h"
#include "m_menu.h"
#include "m_misc.h"
#include "p_local.h"
#include "r_local.h"
#include "st_stuff.h"
#include "v_trans.h"
#include "v_video.h"
#include "w_wad.h"
#include "z_zone.h"

split_layout_t split_layout_2p = SPLIT_HORIZONTAL;

void AM_Start (void);

// A view on the screen, in pixels.
typedef struct
{
    int x, y, w, h;
} splitview_t;

// The players with their automap open (automapactive: any of them), one
// bit each.
static unsigned int automap_players;

// The messages of each player.
typedef struct
{
    char text[HU_MAXLINELENGTH + 1];
    int tics;
    char center[HU_MAXLINELENGTH + 1];
    int centertics;
} splitmessage_t;

static splitmessage_t messages[MAXPLAYERS];

// Each player's palette (damage, item pickups, radiation suit), worked out
// at tic time like the status bar's, so that a menu or a paused game
// keeps it.
static int view_palettes[MAXPLAYERS];

//
// The players on the screen
//

int D_SplitPlayers(int *list)
{
    int n = 0;
    int i;

    if (LOCALGAME)
    {
        for (i = 0; i < localplayers && i < MAXSPLITVIEWS; i++)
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
        for (i = 0; i < MAXPLAYERS && n < MAXSPLITVIEWS; i++)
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
    int list[MAXSPLITVIEWS];
    int n = D_SplitPlayers(list);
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
    int list[MAXSPLITVIEWS];

    return D_SplitPlayers(list) > 0 ? list[0] : consoleplayer;
}

// Five to sixteen players: a grid of views, columns by rows, with the
// players in reading order and a last row that is not full in the middle.
// The grid's cells are as near the shape of Doom's 4:3 view as can be, a
// cell left empty counting against a grid. *numgaps is -1: the screen is
// cleared to black under the views.
static int SplitGrid(int numviews, splitview_t *views, int *numgaps)
{
    const int divider = 1 << crispy->hires;
    double best_score = 0.0;
    int cols = numviews, rows = 1;
    int r, i;
    int cellw, cellh, x0, y0, lastrow;

    for (r = 1; r <= numviews; r++)
    {
        const int c = (numviews + r - 1) / r;
        // the cell's shape, 1.0 for 4:3 (NONWIDEWIDTH x SCREENHEIGHT is
        // shown as 4:3)
        const double shape = (double) SCREENWIDTH * r / ((double) NONWIDEWIDTH * c);
        const double score = fabs(log(shape)) + 0.15 * (c * r - numviews);

        // (a tie, to rounding, keeps the fewer rows)
        if (r == 1 || score < best_score - 1e-9)
        {
            best_score = score;
            cols = c;
            rows = r;
        }
    }

    // an even width for the low detail mode's double columns
    cellw = ((SCREENWIDTH - (cols - 1) * divider) / cols) & ~1;
    cellh = (SCREENHEIGHT - (rows - 1) * divider) / rows;
    x0 = (SCREENWIDTH - (cols * cellw + (cols - 1) * divider)) / 2;
    y0 = (SCREENHEIGHT - (rows * cellh + (rows - 1) * divider)) / 2;
    lastrow = numviews - (rows - 1) * cols;

    for (i = 0; i < numviews; i++)
    {
        const int row = i / cols;
        const int col = i % cols;
        // the last row's views in the middle
        const int shift = (row == rows - 1)
                        ? (cols - lastrow) * (cellw + divider) / 2 : 0;

        views[i].x = (x0 + shift + col * (cellw + divider)) & ~1;
        views[i].y = y0 + row * (cellh + divider);
        views[i].w = cellw;
        views[i].h = cellh;
    }

    *numgaps = -1;

    return numviews;
}

// The views of the players on the screen, and the gaps between them (the
// dividers, up to two; -1: the screen is cleared under the views). Returns
// the number of views.
static int SplitViews(int numviews, splitview_t *views, splitview_t *gaps,
                      int *numgaps)
{
    const int divider = 1 << crispy->hires;
    // halves of the screen, an even width for the low detail mode's
    // double columns
    const int w = ((SCREENWIDTH - divider) / 2) & ~1;
    const int h = (SCREENHEIGHT - divider) / 2;
    // the bars between the halves
    const splitview_t hbar = { 0, h, SCREENWIDTH, SCREENHEIGHT - 2 * h };
    const splitview_t vbar = { w, 0, SCREENWIDTH - 2 * w, SCREENHEIGHT };
    const splitview_t top = { 0, 0, SCREENWIDTH, h };
    const splitview_t left = { 0, 0, w, SCREENHEIGHT };
    const splitview_t quarter = { 0, 0, w, h };
    int i;

    if (numviews > 4)
    {
        return SplitGrid(numviews, views, numgaps);
    }

    *numgaps = 1;

    if (numviews <= 2)
    {
        if (split_layout_2p == SPLIT_VERTICAL)
        {
            // player 1 on the left, player 2 on the right
            views[0] = left;
            views[1] = left;
            views[1].x = SCREENWIDTH - w;
            gaps[0] = vbar;
        }
        else
        {
            // player 1 above, player 2 below
            views[0] = top;
            views[1] = top;
            views[1].y = SCREENHEIGHT - h;
            gaps[0] = hbar;
        }

        return 2;
    }

    for (i = 0; i < 4; i++)
    {
        views[i] = quarter;
        views[i].x = (i & 1) ? SCREENWIDTH - w : 0;
        views[i].y = (i & 2) ? SCREENHEIGHT - h : 0;
    }

    gaps[0] = hbar;

    if (numviews == 3)
    {
        // player 1 on the top half, players 2 and 3 on the quarters below
        views[0] = top;
        views[1] = views[2];
        views[2] = views[3];
        gaps[1] = vbar;
        gaps[1].y = SCREENHEIGHT - h;
        gaps[1].h = h;
    }
    else
    {
        // a quarter each
        gaps[1] = vbar;
        numviews = 4;
    }

    *numgaps = 2;

    return numviews;
}

static void FillBlack(const splitview_t *r)
{
    if (r->w > 0 && r->h > 0)
    {
#ifndef CRISPY_TRUECOLOR
        V_DrawFilledBox(r->x, r->y, r->w, r->h, 0);
#else
        V_DrawFilledBox(r->x, r->y, r->w, r->h, pal_color[0]);
#endif
    }
}

//
// Automaps
//

boolean D_SplitAutomapOpen(int player)
{
    return automapactive && (automap_players & (1u << player)) != 0;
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

    if (player != D_SplitFirstPlayer())
    {
        AM_SplitOpened(player);
    }
}

void D_SplitCloseAutomap(int player)
{
    int list[MAXSPLITVIEWS];
    int n, i;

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
    n = D_SplitPlayers(list);

    for (i = 0; i < n; i++)
    {
        if (list[i] == player)
        {
            pspr_interp_view[i] = false;
        }
    }
}

void D_SplitToggleAutomap(int player)
{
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
// Messages and palettes
//

static void BuildHUDPlayerColors(void);

void D_SplitStart(void)
{
    memset(messages, 0, sizeof(messages));
    memset(view_palettes, 0, sizeof(view_palettes));
    BuildHUDPlayerColors();
}

boolean D_SplitShortMessages(void)
{
    return D_SplitPlayers(NULL) >= 5;
}

// The short message for a message, with five players or more: a locked
// door or switch says the key it needs.
static const char *ShortMessage(const char *message)
{
    static const struct
    {
        const char *message;
        int color;
        const char *key;
    } keys[] = {
        { PD_BLUEK,   CR_BLUE, "BLUE" },
        { PD_BLUEO,   CR_BLUE, "BLUE" },
        { PD_REDK,    CR_RED,  "RED" },
        { PD_REDO,    CR_RED,  "RED" },
        { PD_YELLOWK, CR_GOLD, "YELLOW" },
        { PD_YELLOWO, CR_GOLD, "YELLOW" },
    };
    static char text[32];
    unsigned int i;

    for (i = 0; i < arrlen(keys); i++)
    {
        if (!strcmp(message, DEH_String(keys[i].message)))
        {
            M_snprintf(text, sizeof(text), "%s%s%s KEY?", crstr[keys[i].color],
                       keys[i].key, crstr[CR_NONE]);
            return text;
        }
    }

    return message;
}

void D_SplitTicker(void)
{
    int list[MAXSPLITVIEWS];
    const int n = D_SplitPlayers(list);
    const boolean shortmessages = (n >= 5);
    int i;

    for (i = 0; i < n; i++)
    {
        const int playernum = list[i];
        splitmessage_t *const m = &messages[playernum];
        player_t *const p = &players[playernum];
        const boolean first = (i == 0);

        view_palettes[playernum] = playeringame[playernum]
                                 ? ST_PlayerPalette(p) : 0;

        if (m->tics > 0)
        {
            m->tics--;
        }

        if (m->centertics > 0)
        {
            m->centertics--;
        }

        if (showMessages || (first && message_dontfuckwithme))
        {
            // A secret found: in the middle, or a message like the others
            // with five players or more.
            if (p->centermessage && shortmessages)
            {
                M_StringCopy(m->text, "SECRET FOUND", sizeof(m->text));
                m->tics = HU_MSGTIMEOUT;
                p->centermessage = NULL;
            }
            else if (p->centermessage)
            {
                M_StringCopy(m->center, p->centermessage, sizeof(m->center));
                m->centertics = 5 * TICRATE / 2; // [crispy] 2.5 seconds
                p->centermessage = NULL;
            }

            if (p->message)
            {
                M_StringCopy(m->text, shortmessages ? ShortMessage(p->message)
                                                    : p->message,
                             sizeof(m->text));
                m->tics = HU_MSGTIMEOUT;
                p->message = NULL;

                if (first)
                {
                    message_dontfuckwithme = false;
                }
            }
        }
    }
}

void D_SplitRefreshMessage(int playernum)
{
    splitmessage_t *const m = &messages[playernum];

    if (m->text[0] != '\0')
    {
        m->tics = HU_MSGTIMEOUT;
    }
}

//
// The HUD of a view: the status bar's numbers, keys and face, drawn in
// the corners of the view (320x200 coordinates).
//

static patch_t *CachePatch(const char *name)
{
    return W_CacheLumpName(DEH_String(name), PU_CACHE);
}

static patch_t *TallNum(int digit)
{
    char name[9];

    M_snprintf(name, sizeof(name), "STTNUM%d", digit);
    return CachePatch(name);
}

// Draws a number with its last digit ending at x; returns where it starts.
static int DrawTallNum(int x, int y, int num)
{
    const boolean negative = num < 0;

    if (negative)
    {
        num = -num;
    }

    num = MIN(num, 999);

    do
    {
        patch_t *const digit = TallNum(num % 10);

        x -= SHORT(digit->width);
        V_DrawPatch(x, y, digit);
        num /= 10;
    } while (num > 0);

    if (negative)
    {
        patch_t *const minus = CachePatch("STTMINUS");

        x -= SHORT(minus->width);
        V_DrawPatch(x, y, minus);
    }

    return x;
}

// [AYCDoom] The numbers of the HUD in the HUD font (STCFN), not the status
// bar's: with five views or more, whose play area the big digits would
// hide too much of. Right-aligned at x; returns where they start.
static int DrawSmallNum(int x, int y, int num)
{
    const boolean negative = num < 0;

    if (negative)
    {
        num = -num;
    }

    num = MIN(num, 999);

    do
    {
        patch_t *const digit = hu_font['0' + num % 10 - HU_FONTSTART];

        x -= SHORT(digit->width);
        V_DrawPatch(x, y, digit);
        num /= 10;
    } while (num > 0);

    if (negative)
    {
        patch_t *const minus = hu_font['-' - HU_FONTSTART];

        x -= SHORT(minus->width);
        V_DrawPatch(x, y, minus);
    }

    return x;
}

// The views on the screen (D_SplitDrawer): five or more have the small
// numbers, more than eight one number for health and armor.
static int hud_numviews;

#define HUD_SMALL (hud_numviews >= 5)
#define HUD_COMBINED (hud_numviews > 8)

// [AYCDoom] More than five views: no faces, and health and ammo in the
// player's color instead (whatever the Colored HUD setting), which tells
// the views apart.
#define HUD_PLAYERCOLORS (hud_numviews > 5)

static byte hud_player_colors[MAXPLAYERS][256];

// The brightness of a color of PLAYPAL: its brightest component.
static int PaletteValue(const byte *playpal, int c)
{
    return MAX(playpal[3 * c], MAX(playpal[3 * c + 1], playpal[3 * c + 2]));
}

// The HUD's player colors: each color of the palette as the shade of the
// player's color ramp (player 1's green, light to dark, in the colors the
// player's sprites have) that is about as bright, the brightest shade of
// the HUD font's red as the lightest of the ramp.
static void BuildHUDPlayerColors(void)
{
    const byte *const playpal = W_CacheLumpName(DEH_String("PLAYPAL"),
                                                PU_CACHE);
    int player, c, i;

    for (player = 0; player < MAXPLAYERS; player++)
    {
        const byte *const tr = R_PlayerTranslation(player);
        byte ramp[16];
        int rampv[16];

        for (i = 0; i < 16; i++)
        {
            ramp[i] = tr != NULL ? tr[0x70 + i] : 0x70 + i;
            rampv[i] = PaletteValue(playpal, ramp[i]);
        }

        for (c = 0; c < 256; c++)
        {
            const int target = PaletteValue(playpal, c) * rampv[0] / 255;
            int best = 0;

            for (i = 1; i < 16; i++)
            {
                if (abs(rampv[i] - target) < abs(rampv[best] - target))
                {
                    best = i;
                }
            }

            hud_player_colors[player][c] = ramp[best];
        }
    }
}

static int DrawHUDNum(int x, int y, int num)
{
    return HUD_SMALL ? DrawSmallNum(x, y, num) : DrawTallNum(x, y, num);
}

static void DrawHUDPercent(int x, int y)
{
    V_DrawPatch(x, y, HUD_SMALL ? hu_font['%' - HU_FONTSTART]
                                : CachePatch("STTPRCNT"));
}

static byte *HUDColor(byte *color)
{
    return (crispy->coloredhud & COLOREDHUD_BAR) ? color : NULL;
}

static byte *HealthColor(const player_t *p)
{
    if ((p->cheats & CF_GODMODE) || p->powers[pw_invulnerability])
        return HUDColor(cr[CR_GRAY]);
    else if (p->health < 25)
        return HUDColor(cr[CR_RED]);
    else if (p->health < 50)
        return HUDColor(cr[CR_GOLD]);
    else if (p->health <= 100)
        return HUDColor(cr[CR_GREEN]);
    else
        return HUDColor(cr[CR_BLUE]);
}

static byte *ArmorColor(const player_t *p)
{
    if ((p->cheats & CF_GODMODE) || p->powers[pw_invulnerability])
        return HUDColor(cr[CR_GRAY]);
    else if (p->armortype >= 2)
        return HUDColor(cr[CR_BLUE]);
    else if (p->armortype == 1)
        return HUDColor(cr[CR_GREEN]);
    else
        return HUDColor(cr[CR_RED]);
}

static byte *AmmoColor(int ammo, int fullammo)
{
    if (ammo < fullammo / 4)
        return HUDColor(cr[CR_RED]);
    else if (ammo < fullammo / 2)
        return HUDColor(cr[CR_GOLD]);
    else if (ammo <= fullammo)
        return HUDColor(cr[CR_GREEN]);
    else
        return HUDColor(cr[CR_BLUE]);
}

static int Frags(int playernum)
{
    const player_t *const p = &players[playernum];
    int frags = 0;
    int i;

    for (i = 0; i < MAXPLAYERS; i++)
    {
        if (i != playernum)
            frags += p->frags[i];
        else
            frags -= p->frags[i];
    }

    return frags;
}

// The width of a character of HUD text.
static int CharWidth(int c)
{
    c = toupper(c);

    return (c >= HU_FONTSTART && c <= '_')
         ? SHORT(hu_font[c - HU_FONTSTART]->width) : 4;
}

// The characters of HUD text from s to end (with Crispy's color codes,
// which stay on after it) from x, cut at maxx (when too long).
static void DrawSpan(int x, int y, int maxx, const char *s, const char *end)
{
    for (; s < end && *s != '\0'; s++)
    {
        const int c = toupper((unsigned char) *s);

        if (c == cr_esc)
        {
            if (s[1] >= '0' && s[1] <= '0' + CRMAX - 1)
            {
                s++;
                dp_translation = (crispy->coloredhud & COLOREDHUD_TEXT)
                               ? cr[(int) (*s - '0')] : NULL;
            }
        }
        else if (c >= HU_FONTSTART && c <= '_')
        {
            patch_t *const patch = hu_font[c - HU_FONTSTART];
            const int w = SHORT(patch->width);

            if (x + w > maxx)
            {
                break;
            }

            V_DrawPatch(x, y, patch);
            x += w;
        }
        else
        {
            x += 4;

            if (x >= maxx)
            {
                break;
            }
        }
    }
}

#define LINEHEIGHT (SHORT(hu_font[0]->height) + 1)

// HUD text word wrapped to the lines that fit from x to maxx (a word too
// long for a line goes on over the next one), each of them centered there
// or not, from y down to maxy at most. Returns the number of lines, drawn
// or (draw false) not.
static int WrapText(int x, int y, int maxx, int maxy, boolean center,
                    const char *text, boolean draw)
{
    const int lineh = LINEHEIGHT;
    const char *s = text;
    int lines = 0;

    while (*s != '\0' && y + lineh - 1 <= maxy)
    {
        const char *p, *end = NULL, *next = NULL;
        int w = 0, endw = 0;

        // no spaces at the start of a line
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

            if (*p == cr_esc && p[1] != '\0')
            {
                p++;
                continue;
            }

            if (*p == ' ')
            {
                // a place to break the line
                end = p;
                endw = w;
                next = p + 1;
            }

            w += CharWidth((unsigned char) *p);

            if (w > maxx - x)
            {
                if (end == NULL || end == s)
                {
                    // one word too long: cut it (one character at least)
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
        y += lineh;
        lines++;
    }

    dp_translation = NULL;

    return lines;
}

static void DrawWrappedText(int x, int y, int maxx, int maxy, boolean center,
                            const char *text)
{
    WrapText(x, y, maxx, maxy, center, text, true);
}

// The key cards and skull keys of a player, in a row ending at x.
static void DrawKeys(int x, int y, const player_t *p)
{
    int i;

    for (i = NUMCARDS / 2 - 1; i >= 0; i--)
    {
        const boolean card = p->cards[i];
        const boolean skull = p->cards[i + 3];
        char name[9];
        int num;
        patch_t *patch;

        if (!card && !skull)
        {
            continue;
        }

        // [crispy] combined card and skull keys, if the PWAD has them
        num = card ? i : i + 3;

        if (card && skull)
        {
            M_snprintf(name, sizeof(name), "STKEYS%d", i + 6);

            if (W_CheckNumForName(DEH_String(name)) >= 0)
            {
                num = i + 6;
            }
            else
            {
                num = i + 3;
            }
        }

        M_snprintf(name, sizeof(name), "STKEYS%d", num);
        patch = CachePatch(name);
        x -= SHORT(patch->width) + 2;
        V_DrawPatch(x, y, patch);
    }
}

static void DrawCrosshair(int cx, int cy, const player_t *p)
{
    extern byte *R_LaserspotColor (void);
    patch_t *patch;

    if (crispy->crosshair != CROSSHAIR_STATIC
     || weaponinfo[p->readyweapon].ammo == am_noammo
     || p->playerstate != PST_LIVE
     || (automapactive && !crispy->automapoverlay)
     || menuactive || paused)
    {
        return;
    }

    patch = W_CacheLumpNum(laserpatch[crispy->crosshairtype].l, PU_CACHE);

    dp_translucent = true;
    dp_translation = R_LaserspotColor();

    V_DrawPatch(cx - laserpatch[crispy->crosshairtype].w,
                cy - laserpatch[crispy->crosshairtype].h, patch);

    dp_translucent = false;
    dp_translation = NULL;
}

static void DrawHUD(int playernum, const splitview_t *view)
{
    const player_t *const p = &players[playernum];
    const splitmessage_t *const m = &messages[playernum];
    const int vx = (view->x >> crispy->hires) - WIDESCREENDELTA;
    const int vy = view->y >> crispy->hires;
    const int vw = view->w >> crispy->hires;
    const int vh = view->h >> crispy->hires;
    patch_t *const digit0 = HUD_SMALL ? hu_font['0' - HU_FONTSTART] : TallNum(0);
    const int numh = SHORT(digit0->height);
    const int digitw = SHORT(digit0->width);
    const int bottom = vy + vh - 2 - numh;
    // A view too short for the face below the messages' line, or a narrow
    // one too short for health and armor above the face: no face; none
    // with more than five views either.
    const boolean noface = HUD_PLAYERCOLORS || vh < 32 + 14
                        || (vw < 2 * vh && vh < 32 + 2 + 2 * (numh + 2) + 12);
    byte *const playercolor = HUD_PLAYERCOLORS
                            ? hud_player_colors[playernum] : NULL;
    // More than eight views: health and armor in one number, or the health
    // alone when it is below the armor.
    const boolean combined = HUD_COMBINED && p->health >= p->armorpoints;
    int x, y, msgmaxx;
    patch_t *patch;

    // A player waiting for room to spawn: that alone, in the middle, or as
    // a message with five views or more.
    if (P_PlayerWaiting(p))
    {
        if (HUD_SMALL)
        {
            DrawWrappedText(vx + 2, vy + 2, vx + vw - 2, vy + vh - 2, false,
                            "RESPAWNING");
        }
        else
        {
            const char *const text = "WAITING TO RESPAWN";
            const int lines = WrapText(vx + 2, 0, vx + vw - 2, vh, true,
                                       text, false);

            DrawWrappedText(vx + 2, vy + (vh - lines * LINEHEIGHT) / 2,
                            vx + vw - 2, vy + vh - 2, true, text);
        }

        return;
    }

    // The crosshair, in the view's center.
    DrawCrosshair(vx + vw / 2, vy + vh / 2, p);

    // The face, bottom left, on the player's color (the weapon is in the
    // middle).
    if (!noface)
    {
        V_DrawPatch(vx + 2, vy + vh - 31, ST_FaceBackground(playernum));

        patch = ST_LocalFacePatch(playernum, &dp_translation);

        if (patch != NULL)
        {
            V_DrawPatch(vx + 2, vy + vh - 32, patch);
        }

        dp_translation = NULL;
    }

    // Health and armor: next to it, or above it in a narrow view (the
    // middle of the view's bottom is left to the weapon), or in its place.
    if (noface)
    {
        x = vx + 2 + 3 * digitw;
        y = bottom;
    }
    else if (vw < 2 * vh)
    {
        x = vx + 2 + 3 * digitw;
        y = vy + vh - 32 - 2 - numh;
    }
    else
    {
        x = vx + 2 + 32 + 2 + 3 * digitw;
        y = bottom;
    }

    dp_translation = playercolor ? playercolor : HealthColor(p);
    DrawHUDNum(x, y, combined ? p->health + p->armorpoints : p->health);
    dp_translation = playercolor;
    DrawHUDPercent(x, y);
    dp_translation = NULL;

    if (!HUD_COMBINED)
    {
        dp_translation = ArmorColor(p);
        DrawHUDNum(x, y - numh - 2, p->armorpoints);
        dp_translation = NULL;
        DrawHUDPercent(x, y - numh - 2);
    }

    // Ammo of the weapon in hand, bottom right, keys above it.
    if (weaponinfo[p->readyweapon].ammo != am_noammo)
    {
        const ammotype_t ammo = weaponinfo[p->readyweapon].ammo;

        dp_translation = playercolor ? playercolor
                       : AmmoColor(p->ammo[ammo], p->maxammo[ammo]);
        DrawHUDNum(vx + vw - 2, bottom, p->ammo[ammo]);
        dp_translation = NULL;
    }

    DrawKeys(vx + vw - 2, bottom - 10, p);

    // Frags, top right; with five views or more, not while a message is
    // shown (it takes the line).
    msgmaxx = vx + vw - 2;

    if (deathmatch && !(HUD_SMALL && m->tics > 0))
    {
        const int frags = Frags(playernum);

        dp_translation = HUDColor(frags < 0 ? cr[CR_RED] :
                                  frags == 0 ? cr[CR_GOLD] : cr[CR_GREEN]);
        msgmaxx = DrawHUDNum(vx + vw - 2, vy + 2, frags) - 4;
        dp_translation = NULL;
    }

    // Messages, top left; the centered one (a secret found) in the middle;
    // on as many lines as they need in the view.
    if (m->tics > 0)
    {
        DrawWrappedText(vx + 2, vy + 2, msgmaxx, vy + vh - 2, false, m->text);
    }

    if (m->centertics > 0)
    {
        DrawWrappedText(vx + 2, vy + vh / 2 - 24, vx + vw - 2, vy + vh - 2,
                        true, m->center);
    }
}

//
// The views
//

void D_SplitDrawer(void)
{
    static int last_w[MAXSPLITVIEWS], last_h[MAXSPLITVIEWS];
    int list[MAXSPLITVIEWS];
    splitview_t views[MAXSPLITVIEWS];
    splitview_t gaps[2];
    i_viewpalette_t palettes[MAXSPLITVIEWS];
    const boolean saved_automapactive = automapactive;
    const int numplayers = D_SplitPlayers(list);
    int numviews, numgaps;
    int i;

    numviews = SplitViews(numplayers, views, gaps, &numgaps);
    hud_numviews = numviews;

    if (numgaps < 0)
    {
        const splitview_t screen = { 0, 0, SCREENWIDTH, SCREENHEIGHT };

        FillBlack(&screen);
        numgaps = 0;
    }

    for (i = 0; i < numviews; i++)
    {
        const int playernum = i < numplayers ? list[i] : -1;
        player_t *const p = playernum >= 0 ? &players[playernum] : NULL;
        const splitview_t *const view = &views[i];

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

        DrawHUD(playernum, view);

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
