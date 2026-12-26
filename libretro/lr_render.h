//
// AYCDoom: drawing options that every game's renderer shares
// (lr_render.c): Visuals > Textureless Flats, and the views of the Low and
// Potato detail levels.
//

#ifndef LR_RENDER_H
#define LR_RENDER_H

#include "doomtype.h"

// Visuals > Textureless Flats, as FastDoom's Flat and Flatter visplanes:
// floors and ceilings in the most common color of their flat, lit as the
// flat would be (LR_FLATS_LIT) or at full brightness (LR_FLATS_FULLBRIGHT).
enum
{
    LR_FLATS_TEXTURED,
    LR_FLATS_LIT,
    LR_FLATS_FULLBRIGHT,
};

extern int lr_flat_surfaces;

// A flat of one color, the most common color of the flat lump: what a
// renderer draws a floor or a ceiling from in place of the flat. Twice a
// flat's size, so that a scrolling flat may start in it anywhere.
byte *LR_SolidFlat(int lump);

// Forget the flats' colors (other WADs are loaded).
void LR_ResetFlatColors(void);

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
