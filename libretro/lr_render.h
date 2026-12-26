//
// AYCDoom: drawing options that every game's renderer shares
// (lr_render.c): Visuals > Textureless Visplanes, Walls and Sky, the views
// of the Low and Potato detail levels, and Multiplayer > Automap Opponent
// Peek.
//

#ifndef LR_RENDER_H
#define LR_RENDER_H

#include <string.h>

#include "doomtype.h"

// Visuals > Textureless Visplanes and Textureless Walls, as FastDoom's
// Flat and Flatter visplanes and walls: floors and ceilings (visplanes)
// or walls in one color each, the most common color of their flat or
// texture, lit as the flat or texture would be (LR_TEXTURELESS_LIT) or
// at full brightness (LR_TEXTURELESS_FULLBRIGHT).
enum
{
    LR_TEXTURELESS_OFF,
    LR_TEXTURELESS_LIT,
    LR_TEXTURELESS_FULLBRIGHT,
};

extern int lr_textureless_visplanes;
extern int lr_textureless_walls;

// Visuals > Textureless Sky: the sky in the most common color of its
// texture (of both its layers, in a Hexen sky of two)
extern boolean lr_textureless_sky;

// Multiplayer > Automap Opponent Peek: the automap shows the other players
// in deathmatch too, as in co-op. LR_AutomapPeek: whether it does now,
// never in a network game (net_client_connected: the games' own netplay,
// players on other computers).
extern boolean lr_automap_peek;
boolean LR_AutomapPeek(void);

// The color of a flat lump (its most common color), where a solid span
// drawer reads it: what a renderer sets ds_source to in place of the
// flat.
byte *LR_FlatColor(int lump);

// Forget the flats' colors (other WADs are loaded).
void LR_ResetFlatColors(void);

// A texture's picture, to find its colors: width * height pixels, column
// after column, each a color, or -1 where none of its patches is.
// LR_NewPicture gives one with no pixels (NULL if there is no memory, to
// be freed with free()); LR_DrawPatchInPicture draws a patch lump in it,
// at originx, originy, as a game composes a texture (the tall patches of
// DeePsea included); LR_MostCommonColor gives the most common color of
// count pixels (the lowest of those as common, 0 if there are none).
short *LR_NewPicture(int width, int height);
void LR_DrawPatchInPicture(short *picture, int width, int height,
                           int lump, int originx, int originy);
int LR_MostCommonColor(const short *picture, int count);

// A row of count pixels of one color from dest, as the solid span drawers
// fill it.
static inline void LR_FillRow(pixel_t *dest, pixel_t color, int count)
{
#ifndef CRISPY_TRUECOLOR
    if (count > 0)
    {
        memset(dest, color, count);
    }
#else
    while (count-- > 0)
    {
        *dest++ = color;
    }
#endif
}

// A column of count pixels of one color down from dest, rows pitch
// pixels apart, as the solid column drawers fill it.
static inline void LR_FillColumn(pixel_t *dest, pixel_t color, int count,
                                 int pitch)
{
    while (count-- > 0)
    {
        *dest = color;
        dest += pitch;
    }
}

// Detail levels: High, Low (DOOM's: columns two pixels wide) and Potato
// (FastDoom's: four pixels wide).
#define LR_DETAIL_POTATO 2

// A view drawn (1 << shift) times narrower than it is, at its left (narrow
// columns of each row, from rows[y] + x), made as wide as it is (width
// columns), each column repeated (1 << shift) times; the last column fills
// what is left of a width that is not a whole number of them.
void LR_WidenView(pixel_t *const *rows, int x, int narrow, int width,
                  int height, int shift);

#endif
