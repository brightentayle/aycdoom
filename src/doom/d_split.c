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

#include "lr_splitview.h"

split_layout_t split_layout_2p = SPLIT_HORIZONTAL;
split_layout_t split_layout_3p = SPLIT_HORIZONTAL;
split_layout_t split_layout_4p = SPLIT_HORIZONTAL;
split_layout_t split_layout_8p = LR_SPLIT_BOXED;

void AM_Start (void);

// A view on the screen, in pixels.
typedef lr_splitview_t splitview_t;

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

// The views of the players on the screen, in rows (lr_splitview.c), the
// screen black under them.
static int SplitViews(int numviews, splitview_t *views, lr_splitgrid_t *grid)
{
    lr_split_layouts_t layouts;

    layouts.layout2p = split_layout_2p;
    layouts.layout3p = split_layout_3p;
    layouts.layout4p = split_layout_4p;
    layouts.layout8p = split_layout_8p;

    return LR_SplitGridViews(numviews, &layouts, views, grid);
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

static patch_t *MinusPatch(boolean big)
{
    return big ? CachePatch("STTMINUS") : hu_font['-' - HU_FONTSTART];
}

static patch_t *DigitPatch(boolean big, int digit)
{
    return big ? TallNum(digit) : hu_font['0' + digit - HU_FONTSTART];
}

// [AYCDoom] With smaller views, the numbers of the HUD are in the HUD font
// (STCFN), not the status bar's (STTNUM), which would hide too much of the
// view.
static patch_t *PercentPatch(boolean big)
{
    return big ? CachePatch("STTPRCNT") : hu_font['%' - HU_FONTSTART];
}

// Draws a number, big or small, with its last digit ending at x; returns
// where it starts.
static int DrawNum(boolean big, int x, int y, int num)
{
    const boolean negative = num < 0;

    if (negative)
    {
        num = -num;
    }

    num = MIN(num, 999);

    do
    {
        patch_t *const digit = DigitPatch(big, num % 10);

        x -= SHORT(digit->width);
        V_DrawPatch(x, y, digit);
        num /= 10;
    } while (num > 0);

    if (negative)
    {
        patch_t *const minus = MinusPatch(big);

        x -= SHORT(minus->width);
        V_DrawPatch(x, y, minus);
    }

    return x;
}

// The empty columns at the left of a patch.
static int PatchLead(const patch_t *patch)
{
    const int w = SHORT(patch->width);
    int x;

    for (x = 0; x < w; x++)
    {
        const column_t *const column = (const column_t *)
            ((const byte *) patch + LONG(patch->columnofs[x]));

        if (column->topdelta != 0xff)
        {
            return x;
        }
    }

    return 0;
}

// The sizes of the HUD's numbers, big or small.
typedef struct
{
    boolean big;
    int height;         // a digit's
    int digitw;         // a 0's
    int percentw;       // the percent sign's
    int lead;           // the empty columns at the left of a 1
} hudfont_t;

static void GetHUDFont(hudfont_t *font, boolean big)
{
    patch_t *const digit0 = DigitPatch(big, 0);

    font->big = big;
    font->height = SHORT(digit0->height);
    font->digitw = SHORT(digit0->width);
    font->percentw = SHORT(PercentPatch(big)->width);
    font->lead = PatchLead(DigitPatch(big, 1));
}

// Where a number ends (its percent sign starts) for a full health of 100
// to start at x.
static int NumberEnd(const hudfont_t *font, int x)
{
    return x + 3 * font->digitw - font->lead;
}

// The players on the screen (D_SplitDrawer).
static int hud_numplayers;

// The HUD of a view, as the screen layouts have it (the size of its view,
// the views of its row and the rows of the screen).
typedef enum
{
    // the status bar's numbers and keys: the face at the bottom left with
    // armor above health next to it, the keys above the ammo at the bottom
    // right
    HUD_BIG,
    // the same, keys, armor and health at the bottom left, the face at
    // the bottom right with the ammo above it
    HUD_BIGNARROW,
    // the HUD font's numbers, the tiny keys: keys, armor and health at the
    // bottom left, the face at the bottom right with the ammo above it
    HUD_SMALL,
    // the health (and armor, in one number) at the bottom left, a strip of
    // the face in the middle, the keys above the ammo at the bottom right
    HUD_TINY,
    // the keys above a strip of the face at the bottom left, the ammo above
    // the health (and armor) at the bottom right
    HUD_TINYNARROW,
    // four players head-to-head: the face in the corner at the middle of
    // the screen, the frags on it and the status bar's keys beyond it;
    // armor, health and ammo along the bottom in the HUD font
    HUD_HEADTOHEAD,
} hudstyle_t;

static hudstyle_t HUDStyle(const lr_splitgrid_t *grid, int numviews, int view)
{
    const int cols = grid->cols[view];

    if (grid->headtohead && numviews == 4)
    {
        return HUD_HEADTOHEAD;
    }

    switch (grid->rows)
    {
        case 1:
            return cols <= 2 ? HUD_BIG : cols == 3 ? HUD_BIGNARROW : HUD_SMALL;

        case 2:
            return cols <= 2 ? HUD_BIG : HUD_SMALL;

        case 3:
            return cols <= 3 ? HUD_SMALL
                 : cols == 4 ? HUD_TINY : HUD_TINYNARROW;

        default:
            return cols <= 4 ? HUD_TINY : HUD_TINYNARROW;
    }
}

static byte hud_player_colors[MAXPLAYERS][256];

// The brightness of a color of PLAYPAL: its brightest component.
static int PaletteValue(const byte *playpal, int c)
{
    return MAX(playpal[3 * c], MAX(playpal[3 * c + 1], playpal[3 * c + 2]));
}

byte *D_SplitPlayerColors(int playernum)
{
    static boolean built;

    if (!built)
    {
        BuildHUDPlayerColors();
        built = true;
    }

    return hud_player_colors[BETWEEN(0, MAXPLAYERS - 1, playernum)];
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

// The key cards and skull keys of a player: the status bar's (big) or the
// tiny ones of the smaller views (AYKEYS0 to AYKEYS5, the core's own, in
// the same order, lr_builtin.h). Returns how many.
static int PlayerKeys(const player_t *p, boolean big, patch_t **keys)
{
    int i, n = 0;

    for (i = 0; i < NUMCARDS / 2; i++)
    {
        const boolean card = p->cards[i];
        const boolean skull = p->cards[i + 3];
        char name[9];
        int num;

        if (!card && !skull)
        {
            continue;
        }

        num = card ? i : i + 3;

        // [crispy] combined card and skull keys, if the PWAD has them (the
        // skull key otherwise)
        if (card && skull)
        {
            num = i + 3;
            M_snprintf(name, sizeof(name), "STKEYS%d", i + 6);

            if (big && W_CheckNumForName(DEH_String(name)) >= 0)
            {
                num = i + 6;
            }
        }

        M_snprintf(name, sizeof(name), "AYKEYS%d", num);

        if (big || W_CheckNumForName(DEH_String(name)) < 0)
        {
            M_snprintf(name, sizeof(name), "STKEYS%d", num);
        }

        keys[n++] = CachePatch(name);
    }

    return n;
}

typedef enum
{
    ALIGN_LEFT,
    ALIGN_RIGHT,
    ALIGN_CENTER,
} align_t;

// The keys of a player in a row at x (its left, right or middle), 2 pixels
// apart (the tiny ones 1).
static void DrawKeys(int x, int y, align_t align, boolean big,
                     const player_t *p)
{
    const int gap = big ? 2 : 1;
    patch_t *keys[NUMCARDS / 2];
    const int n = PlayerKeys(p, big, keys);
    int i, w = 0;

    for (i = 0; i < n; i++)
    {
        w += SHORT(keys[i]->width) + (i > 0 ? gap : 0);
    }

    x = align == ALIGN_LEFT ? x : align == ALIGN_RIGHT ? x - w : x - w / 2;

    for (i = 0; i < n; i++)
    {
        V_DrawPatch(x, y, keys[i]);
        x += SHORT(keys[i]->width) + gap;
    }
}

// The face and its background (STFB), as on the status bar, and the tiny
// key icons'.
#define FACEW 35
#define FACEH 31
#define TINYKEYH 5
#define BIGKEYH 7

// The height of a strip of the face (its eyes), in the smallest views.
#define FACESTRIPH 10

// The smallest scale of the weapon sprites of a view (R_SetSplitViewSize).
// In the smallest views, those of fifteen and sixteen players, the weapon
// sprites are larger than the view's width and height would have them, so
// that the strip of the face does not hide them: as large as the view's
// height over 150 (the 200 rows of the screen at 4/3 of the view's
// height). The shotgun then shows above the strip, its muzzle somewhat
// below the middle of the view (the crosshair), as tall views of fifteen
// players and short ones of sixteen alike have it.
#define WEAPONSCALE_ROWS 150

static fixed_t WeaponMinScale(int numviews, int viewheight)
{
    if (numviews >= 15)
    {
        return (fixed_t) ((int64_t) FRACUNIT * viewheight / WEAPONSCALE_ROWS);
    }

    return 0;
}

// The face of a player on its background in a box of w by h, at most the
// background's size: the middle of the face (its eyes when shorter), the
// box keeping the background's border all round. The face is drawn a row
// above the background, as on the status bar.
static void DrawFaceBox(int playernum, int x, int y, int w, int h)
{
    patch_t *const back = ST_FaceBackground(playernum);
    const int bw = SHORT(back->width);
    const int bh = SHORT(back->height);
    byte *translation = NULL;
    patch_t *const face = ST_LocalFacePatch(playernum, &translation);

    w = MIN(w, bw);
    h = MIN(h, bh);

    // the status bar's background has no border at the bottom: none at
    // its full height, else its top row
    ST_DrawFaceBox(x, y, w, h, (bw - w) / 2, (bh - h + 1) / 2, back, face,
                   translation, -1,
                   h == bh ? FACEBOX_LEFT | FACEBOX_RIGHT | FACEBOX_TOP
                           : FACEBOX_BORDERS | FACEBOX_TOPATBOTTOM);
}

// A number in the status bar's small yellow digits (STYSNUM, those of the
// weapons owned and the automap's marks), its last digit ending at x.
static void DrawYellowNum(int x, int y, int num)
{
    const boolean negative = num < 0;

    if (negative)
    {
        num = -num;
    }

    num = MIN(num, 999);

    do
    {
        char name[9];
        patch_t *digit;

        M_snprintf(name, sizeof(name), "STYSNUM%d", num % 10);
        digit = CachePatch(name);
        x -= SHORT(digit->width);
        V_DrawPatch(x, y, digit);
        num /= 10;
    } while (num > 0);

    if (negative)
    {
        patch_t *const minus = hu_font['-' - HU_FONTSTART];

        dp_translation = cr[CR_GOLD];
        x -= SHORT(minus->width);
        V_DrawPatch(x, y, minus);
        dp_translation = NULL;
    }
}

// The frags of a player on their face (the face in a box of w by h at x,
// y), at its bottom right.
static void DrawFaceFrags(int playernum, int x, int y, int w, int h)
{
    const int digith = SHORT(CachePatch("STYSNUM0")->height);

    DrawYellowNum(x + w - 2, y + h - 2 - digith, Frags(playernum));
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

// The HUD of a view, in its style (HUDStyle); viewindex for the corner of
// the face head-to-head; noface: the face is elsewhere (eight players
// head-to-head).
static void DrawHUD(int playernum, int viewindex, const splitview_t *view,
                    hudstyle_t style, boolean noface)
{
    const player_t *const p = &players[playernum];
    const splitmessage_t *const m = &messages[playernum];
    const int vx = (view->x >> crispy->hires) - WIDESCREENDELTA;
    const int vy = view->y >> crispy->hires;
    const int vw = view->w >> crispy->hires;
    const int vh = view->h >> crispy->hires;
    const boolean big = (style == HUD_BIG || style == HUD_BIGNARROW);
    const boolean tiny = (style == HUD_TINY || style == HUD_TINYNARROW);
    // the status bar's keys with its numbers, and head-to-head
    const boolean bigkeys = big || style == HUD_HEADTOHEAD;
    const int keyh = bigkeys ? BIGKEYH : TINYKEYH;
    const int margin = tiny ? 1 : 2;
    // [AYCDoom] the smaller views of five players or more: health, armor,
    // ammo and frags in the player's color (whatever the Colored HUD
    // setting), which tells the views apart
    byte *const playercolor = (hud_numplayers >= 5 && !big
                               && style != HUD_HEADTOHEAD)
                            ? hud_player_colors[playernum] : NULL;
    const ammotype_t ammo = weaponinfo[p->readyweapon].ammo;
    // (no keys in deathmatch: all the players have them all)
    const boolean keys = !deathmatch;
    hudfont_t font;
    boolean face = !noface;
    int facex = 0, facey = 0, faceh = FACEH;
    int healthx, healthy, armorx = 0, armory = 0, ammox, ammoy;
    int keysx, keysy;
    align_t keysalign = ALIGN_LEFT;
    int msgmaxx = vx + vw - margin;

    GetHUDFont(&font, big);

    // A player waiting for room to spawn: that alone, in the middle, or as
    // a message in the smaller views.
    if (P_PlayerWaiting(p))
    {
        if (!big)
        {
            DrawWrappedText(vx + margin, vy + margin, vx + vw - margin,
                            vy + vh - margin, false, "RESPAWNING");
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

    // Where everything goes (in the view, the right end of the numbers).
    healthy = vh - margin - font.height;
    ammox = vw - margin;
    ammoy = healthy;

    switch (style)
    {
        case HUD_BIG:
            facex = margin;
            facey = vh - 3 - FACEH;
            healthx = NumberEnd(&font, facex + FACEW + 3);
            armorx = healthx;
            armory = healthy - font.height - 1;
            keysx = vw - margin;
            keysy = ammoy - 4 - keyh;
            keysalign = ALIGN_RIGHT;
            break;

        case HUD_BIGNARROW:
        case HUD_SMALL:
            facex = vw - margin - FACEW;
            facey = big ? vh - 3 - FACEH : vh - margin - FACEH;
            healthx = NumberEnd(&font, margin);
            armorx = healthx;
            armory = healthy - font.height - (big ? 1 : 2);
            keysx = margin;
            keysy = armory - 2 - keyh;

            // the face where it does not overlap the left side, the ammo
            // above it
            if (facex < healthx + font.percentw + 2)
            {
                face = false;
            }

            if (face)
            {
                ammoy = facey - (big ? 3 : 2) - font.height;
            }
            break;

        case HUD_TINY:
            faceh = FACESTRIPH;
            facex = (vw - FACEW) / 2 + 2;
            facey = vh - faceh;
            healthx = NumberEnd(&font, margin);
            keysx = vw - margin;
            keysy = ammoy - 1 - keyh;
            keysalign = ALIGN_RIGHT;

            // between the health and the ammo (or the keys), or none
            {
                const int left = healthx + font.percentw + 2;
                const int right = vw - margin - MAX(3 * font.digitw,
                                                    3 * 4 + 2) - 2;

                if (facex < left || facex + FACEW > right)
                {
                    facex = (left + right - FACEW) / 2;
                    face = face && facex >= left;
                }
            }
            break;

        case HUD_TINYNARROW:
            faceh = FACESTRIPH;
            facex = margin;
            facey = vh - margin - faceh;
            healthx = vw - margin - font.percentw;
            ammoy = healthy - font.height - 1;
            keysx = margin;
            keysy = facey - 1 - keyh;

            // the face where it does not overlap the health, or the keys
            // in its place
            if (facex + FACEW + 2 > healthx - 3 * font.digitw)
            {
                face = false;
                keysy = vh - margin - keyh;
            }
            break;

        case HUD_HEADTOHEAD:
        default:
        {
            // the corner at the middle of the screen
            const boolean right = !(viewindex & 1);
            const boolean bottom = !(viewindex & 2);
            // the bottom line beside the face
            const int x0 = right ? 0 : FACEW;
            const int x1 = right ? vw - FACEW : vw;
            int left, rightend;

            facex = right ? vw - FACEW : 0;
            facey = bottom ? vh - FACEH : 0;
            keysx = facex + FACEW / 2;
            keysy = bottom ? facey - 2 - keyh : facey + FACEH + 1;
            keysalign = ALIGN_CENTER;

            armorx = x0 + NumberEnd(&font, margin);
            armory = healthy;
            ammox = x1 - margin;

            // the health in the middle, between the armor and the ammo
            left = armorx + font.percentw;
            rightend = ammox - 3 * font.digitw;
            healthx = (left + rightend - font.percentw) / 2
                    + 3 * font.digitw / 2;
            break;
        }
    }

    // The face, on the player's color.
    if (face)
    {
        DrawFaceBox(playernum, vx + facex, vy + facey, FACEW, faceh);
    }

    // Health; without armor, the health and armor in one number, or the
    // health alone when below the armor.
    dp_translation = playercolor ? playercolor : HealthColor(p);
    DrawNum(big, vx + healthx, vy + healthy,
            (tiny && p->health >= p->armorpoints)
            ? p->health + p->armorpoints : p->health);
    dp_translation = playercolor;
    V_DrawPatch(vx + healthx, vy + healthy, PercentPatch(big));
    dp_translation = NULL;

    if (!tiny)
    {
        dp_translation = playercolor ? playercolor : ArmorColor(p);
        DrawNum(big, vx + armorx, vy + armory, p->armorpoints);
        dp_translation = playercolor;
        V_DrawPatch(vx + armorx, vy + armory, PercentPatch(big));
        dp_translation = NULL;
    }

    // Ammo of the weapon in hand.
    if (ammo != am_noammo)
    {
        dp_translation = playercolor ? playercolor
                       : AmmoColor(p->ammo[ammo], p->maxammo[ammo]);
        DrawNum(big, vx + ammox, vy + ammoy, p->ammo[ammo]);
        dp_translation = NULL;
    }

    if (keys)
    {
        DrawKeys(vx + keysx, vy + keysy, keysalign, bigkeys, p);
    }

    // Frags: on the face head-to-head; otherwise top right, in the smaller
    // views not while a message is shown (it takes the line).
    if (deathmatch && style == HUD_HEADTOHEAD)
    {
        if (face)
        {
            DrawFaceFrags(playernum, vx + facex, vy + facey, FACEW, FACEH);
        }
    }
    else if (deathmatch && !(!big && m->tics > 0))
    {
        const int frags = Frags(playernum);

        dp_translation = playercolor ? playercolor
                       : HUDColor(frags < 0 ? cr[CR_RED] :
                                  frags == 0 ? cr[CR_GOLD] : cr[CR_GREEN]);
        msgmaxx = DrawNum(big, vx + vw - margin, vy + margin, frags) - 4;
        dp_translation = NULL;
    }

    // Messages, top left; the centered one (a secret found) in the middle;
    // on as many lines as they need in the view.
    if (m->tics > 0)
    {
        DrawWrappedText(vx + margin, vy + margin, msgmaxx,
                        vy + vh - margin, false, m->text);
    }

    if (m->centertics > 0)
    {
        DrawWrappedText(vx + 2, vy + vh / 2 - 24, vx + vw - 2, vy + vh - 2,
                        true, m->center);
    }
}

// Eight players head-to-head: the faces in the middle of the screen, four
// by two, with the players' frags; cut to its width when narrower.
static void DrawCenterFaces(const splitview_t *center, const int *list, int n)
{
    const int cx = (center->x >> crispy->hires) - WIDESCREENDELTA;
    const int cy = center->y >> crispy->hires;
    const int cw = center->w >> crispy->hires;
    const int ch = center->h >> crispy->hires;
    const int fw = MIN(FACEW, cw / 4);
    const int fh = MIN(FACEH, ch / 2);
    const int x0 = cx + (cw - 4 * fw) / 2;
    const int y0 = cy + (ch - 2 * fh) / 2;
    int i;

    for (i = 0; i < n && i < 8; i++)
    {
        const int x = x0 + (i % 4) * fw;
        const int y = y0 + (i / 4) * fh;

        if (!playeringame[list[i]])
        {
            continue;
        }

        DrawFaceBox(list[i], x, y, fw, fh);

        if (deathmatch)
        {
            DrawFaceFrags(list[i], x, y, fw, fh);
        }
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
    lr_splitgrid_t grid;
    i_viewpalette_t palettes[MAXSPLITVIEWS];
    const boolean saved_automapactive = automapactive;
    const int numplayers = D_SplitPlayers(list);
    const splitview_t screen = { 0, 0, SCREENWIDTH, SCREENHEIGHT };
    int numviews;
    int i;

    numviews = SplitViews(numplayers, views, &grid);
    hud_numplayers = numplayers;

    FillBlack(&screen);

    for (i = 0; i < numviews; i++)
    {
        const int playernum = i < numplayers ? list[i] : -1;
        player_t *const p = playernum >= 0 ? &players[playernum] : NULL;
        const splitview_t *const view = &views[i];
        const hudstyle_t style = HUDStyle(&grid, numviews, i);
        const fixed_t minscale = WeaponMinScale(numviews, view->h);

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
        if (!r_splitview || scaledviewwidth != view->w || viewheight != view->h
         || pspr_minscale != minscale)
        {
            R_SetSplitViewSize(view->w, view->h, minscale);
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

        DrawHUD(playernum, i, view, style, grid.headtohead && numviews == 8);

        palettes[i].palette = view_palettes[playernum];
    }

    r_viewindex = 0;
    automapactive = saved_automapactive;

    // eight players head-to-head: their faces in the middle
    if (grid.headtohead && numviews == 8)
    {
        DrawCenterFaces(&grid.center, list, MIN(numplayers, numviews));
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
