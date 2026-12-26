//
// AYCDoom: drawing options that every game's renderer shares. See
// lr_render.h.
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

#include <stdlib.h>
#include <string.h>

#include "w_wad.h"
#include "z_zone.h"

#include "lr_render.h"

#define FLATSIZE (64 * 64)

int lr_flat_surfaces = LR_FLATS_TEXTURED;

// The color of each lump drawn as a flat, -1 until it is first drawn.
static short *flat_colors;
static unsigned int flat_colors_lumps;

// The flat of one color last asked for.
static byte solid_flat[2 * FLATSIZE];
static int solid_color = -1;

void LR_ResetFlatColors(void)
{
    free(flat_colors);
    flat_colors = NULL;
    flat_colors_lumps = 0;
    solid_color = -1;
}

// The most common color of a flat (the lowest of those as common), as
// FastDoom works it out.
static int FlatColor(int lump)
{
    if (flat_colors_lumps != numlumps)
    {
        unsigned int i;

        free(flat_colors);
        flat_colors = malloc(numlumps * sizeof(*flat_colors));
        flat_colors_lumps = flat_colors != NULL ? numlumps : 0;

        for (i = 0; i < flat_colors_lumps; i++)
        {
            flat_colors[i] = -1;
        }
    }

    if (flat_colors == NULL)
    {
        return 0;
    }

    if (flat_colors[lump] < 0)
    {
        unsigned int counts[256];
        const byte *flat = W_CacheLumpNum(lump, PU_CACHE);
        int length = W_LumpLength(lump);
        int best = 0;
        int i;

        memset(counts, 0, sizeof(counts));

        if (length > FLATSIZE)
        {
            length = FLATSIZE;
        }

        for (i = 0; i < length; i++)
        {
            counts[flat[i]]++;
        }

        for (i = 1; i < 256; i++)
        {
            if (counts[i] > counts[best])
            {
                best = i;
            }
        }

        flat_colors[lump] = best;
    }

    return flat_colors[lump];
}

byte *LR_SolidFlat(int lump)
{
    const int color = lump >= 0 && (unsigned int) lump < numlumps
                    ? FlatColor(lump) : 0;

    if (color != solid_color)
    {
        memset(solid_flat, color, sizeof(solid_flat));
        solid_color = color;
    }

    return solid_flat;
}

void LR_WidenView(pixel_t *const *rows, int x, int narrow, int width,
                  int height, int shift)
{
    const int n = 1 << shift;
    int y;

    if (shift <= 0 || narrow <= 0)
    {
        return;
    }

    for (y = 0; y < height; y++)
    {
        pixel_t *const row = rows[y] + x;
        int i, k;

        // from the right, where no narrow column is yet overwritten
        for (i = narrow << shift; i < width; i++)
        {
            row[i] = row[narrow - 1];
        }

        for (i = narrow - 1; i >= 0; i--)
        {
            const pixel_t pixel = row[i];
            pixel_t *const dest = row + (i << shift);

            for (k = 0; k < n; k++)
            {
                dest[k] = pixel;
            }
        }
    }
}
