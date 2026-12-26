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

#include "doomtype.h"
#include "i_swap.h"
#include "net_client.h"
#include "v_patch.h"
#include "w_wad.h"
#include "z_zone.h"

#include "lr_render.h"

#define FLATSIZE (64 * 64)

int lr_textureless_visplanes = LR_TEXTURELESS_OFF;
int lr_textureless_walls = LR_TEXTURELESS_OFF;
boolean lr_textureless_sky = false;
boolean lr_automap_peek = false;

boolean LR_AutomapPeek(void)
{
    // never with players on other computers
    return lr_automap_peek && !net_client_connected;
}

// The color of each lump drawn as a flat; flat_known[lump] once it is
// worked out (when the flat is first drawn).
static byte *flat_colors;
static byte *flat_known;
static unsigned int flat_colors_lumps;

void LR_ResetFlatColors(void)
{
    free(flat_colors);
    free(flat_known);
    flat_colors = NULL;
    flat_known = NULL;
    flat_colors_lumps = 0;
}

// The most common color of a flat (the lowest of those as common), as
// FastDoom works it out.
static int FlatColor(int lump)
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

    return best;
}

byte *LR_FlatColor(int lump)
{
    static byte none = 0;

    if (flat_colors_lumps != numlumps)
    {
        LR_ResetFlatColors();
        flat_colors = malloc(numlumps);
        flat_known = calloc(numlumps, 1);

        if (flat_colors == NULL || flat_known == NULL)
        {
            LR_ResetFlatColors();
        }
        else
        {
            flat_colors_lumps = numlumps;
        }
    }

    if (lump < 0 || (unsigned int) lump >= flat_colors_lumps)
    {
        return &none;
    }

    if (!flat_known[lump])
    {
        flat_colors[lump] = FlatColor(lump);
        flat_known[lump] = 1;
    }

    return &flat_colors[lump];
}

short *LR_NewPicture(int width, int height)
{
    short *picture;

    if (width <= 0 || height <= 0)
    {
        return NULL;
    }

    picture = malloc((size_t) width * height * sizeof(*picture));

    if (picture != NULL)
    {
        // -1 in every pixel
        memset(picture, 0xff, (size_t) width * height * sizeof(*picture));
    }

    return picture;
}

void LR_DrawPatchInPicture(short *picture, int width, int height,
                           int lump, int originx, int originy)
{
    const byte *data;
    const patch_t *patch;
    int length, patchwidth, x;

    if (picture == NULL || lump < 0 || (unsigned int) lump >= numlumps)
    {
        return;
    }

    data = W_CacheLumpNum(lump, PU_CACHE);
    length = W_LumpLength(lump);
    patch = (const patch_t *) data;

    if (length < 8)
    {
        return;
    }

    patchwidth = SHORT(patch->width);

    if (patchwidth <= 0 || 8 + 4 * patchwidth > length)
    {
        return;
    }

    for (x = 0; x < patchwidth; x++)
    {
        const int column = originx + x;
        int offset = LONG(patch->columnofs[x]);
        int top = -1;

        if (column < 0 || column >= width)
        {
            continue;
        }

        // the posts of the column, (byte) -1 after the last
        while (offset >= 0 && offset + 1 < length && data[offset] != 0xff)
        {
            const int topdelta = data[offset];
            const int count = data[offset + 1];
            int i;

            // [crispy] DeePsea's tall patches: a post starting no lower
            // than the last starts that much below it
            top = topdelta <= top ? top + topdelta : topdelta;

            if (offset + 3 + count > length)
            {
                break;
            }

            for (i = 0; i < count; i++)
            {
                const int row = originy + top + i;

                if (row >= 0 && row < height)
                {
                    picture[column * height + row] = data[offset + 3 + i];
                }
            }

            offset += count + 4;
        }
    }
}

int LR_MostCommonColor(const short *picture, int count)
{
    unsigned int counts[256];
    int best = 0;
    int i;

    if (picture == NULL)
    {
        return 0;
    }

    memset(counts, 0, sizeof(counts));

    for (i = 0; i < count; i++)
    {
        if (picture[i] >= 0)
        {
            counts[picture[i]]++;
        }
    }

    for (i = 1; i < 256; i++)
    {
        if (counts[i] > counts[best])
        {
            best = i;
        }
    }

    return best;
}

// One row of a narrow view widened, each pixel repeated n times: n is a
// constant where it is used, so that the compiler writes each repeated
// pixel with as few stores as it can (one for all four pixels of Potato
// detail in the 8-bit build), not pixel by pixel.
#define WIDEN_ROW(row, narrow, n)                                       \
    do                                                                  \
    {                                                                   \
        int i_, k_;                                                     \
                                                                        \
        for (i_ = (narrow) - 1; i_ >= 0; i_--)                          \
        {                                                               \
            const pixel_t pixel_ = (row)[i_];                           \
            pixel_t *const dest_ = (row) + i_ * (n);                    \
                                                                        \
            for (k_ = 0; k_ < (n); k_++)                                \
            {                                                           \
                dest_[k_] = pixel_;                                     \
            }                                                           \
        }                                                               \
    } while (0)

void LR_WidenView(pixel_t *const *rows, int x, int narrow, int width,
                  int height, int shift)
{
    int y;

    if (shift <= 0 || narrow <= 0)
    {
        return;
    }

    for (y = 0; y < height; y++)
    {
        pixel_t *const row = rows[y] + x;
        int i;

        // from the right, where no narrow column is yet overwritten
        for (i = narrow << shift; i < width; i++)
        {
            row[i] = row[narrow - 1];
        }

        switch (shift)
        {
            case 1:
                WIDEN_ROW(row, narrow, 2);
                break;

            case 2:
                WIDEN_ROW(row, narrow, 4);
                break;

            default:
                WIDEN_ROW(row, narrow, 1 << shift);
                break;
        }
    }
}
