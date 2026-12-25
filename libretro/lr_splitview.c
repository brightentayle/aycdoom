//
// AYCDoom: the places of the views on a split screen. See lr_splitview.h.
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

#include <math.h>
#include <string.h>

#include "crispy.h"
#include "i_video.h"

#include "lr_splitview.h"

// Five to sixteen players: a grid of views, columns by rows, with the
// players in reading order and a last row that is not full in the middle.
// The grid's cells are as near the shape of Doom's 4:3 view as can be, a
// cell left empty counting against a grid. *numgaps is -1: the screen is
// cleared to black under the views.
static int SplitGrid(int numviews, lr_splitview_t *views, int *numgaps)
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

int LR_SplitViews(int numviews, lr_split_layout_t layout2p,
                  lr_splitview_t *views, lr_splitview_t *gaps, int *numgaps)
{
    const int divider = 1 << crispy->hires;
    // halves of the screen, an even width for the low detail mode's
    // double columns
    const int w = ((SCREENWIDTH - divider) / 2) & ~1;
    const int h = (SCREENHEIGHT - divider) / 2;
    // the bars between the halves
    const lr_splitview_t hbar = { 0, h, SCREENWIDTH, SCREENHEIGHT - 2 * h };
    const lr_splitview_t vbar = { w, 0, SCREENWIDTH - 2 * w, SCREENHEIGHT };
    const lr_splitview_t top = { 0, 0, SCREENWIDTH, h };
    const lr_splitview_t left = { 0, 0, w, SCREENHEIGHT };
    const lr_splitview_t quarter = { 0, 0, w, h };
    int i;

    if (numviews > 4)
    {
        return SplitGrid(numviews, views, numgaps);
    }

    *numgaps = 1;

    if (numviews <= 2)
    {
        if (layout2p == LR_SPLIT_VERTICAL)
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

// A row of cols views, from x0 to x1 (the dividers between them), at
// y, h high.
static void SplitRow(lr_splitview_t *views, int cols, int x0, int x1,
                     int y, int h)
{
    const int divider = 1 << crispy->hires;
    // an even width for the low detail mode's double columns
    const int w = ((x1 - x0 - (cols - 1) * divider) / cols) & ~1;
    // the room left between the views, shared by the dividers (the outer
    // views reach the edges), the views at even columns
    const int gaps = x1 - x0 - cols * w;
    int i;

    for (i = 0; i < cols; i++)
    {
        views[i].x = i == 0 ? x0
                   : i == cols - 1 ? x1 - w
                   : (x0 + i * w + gaps * i / (cols - 1)) & ~1;
        views[i].y = y;
        views[i].w = w;
        views[i].h = h;
    }
}

int LR_SplitGridViews(int numviews, const lr_split_layouts_t *layouts,
                      lr_splitview_t *views, lr_splitgrid_t *grid)
{
    const int divider = 1 << crispy->hires;
    int rowviews[4];
    int rows, row, i, h, y;

    memset(grid, 0, sizeof(*grid));

    numviews = MAX(2, MIN(numviews, LR_MAXSPLITVIEWS));

    // the views in each row, top to bottom
    if (numviews == 2)
    {
        rows = layouts->layout2p == LR_SPLIT_VERTICAL ? 1 : 2;
        rowviews[0] = rowviews[1] = 3 - rows;
    }
    else if (numviews == 3 && layouts->layout3p == LR_SPLIT_VERTICAL)
    {
        rows = 1;
        rowviews[0] = 3;
    }
    else if (numviews == 3)
    {
        rows = 2;
        rowviews[0] = 1;
        rowviews[1] = 2;
    }
    else if (numviews == 4 && layouts->layout4p == LR_SPLIT_VERTICAL)
    {
        rows = 1;
        rowviews[0] = 4;
    }
    else if (numviews == 8 && layouts->layout8p == LR_SPLIT_HEADTOHEAD)
    {
        // three rows of three, the middle one's middle left to the faces
        rows = 3;
        rowviews[0] = rowviews[1] = rowviews[2] = 3;
        grid->headtohead = true;
    }
    else
    {
        const int base = numviews <= 8 ? 2 : numviews <= 15 ? 3 : 4;

        rows = numviews <= 4 ? 2 : base;

        // as many in each row as can be, the fuller rows at the bottom
        for (row = 0; row < rows; row++)
        {
            rowviews[row] = numviews / rows
                          + (row >= rows - numviews % rows);
        }

        grid->headtohead = numviews == 4
                        && layouts->layout4p == LR_SPLIT_HEADTOHEAD;
    }

    grid->rows = rows;
    h = (SCREENHEIGHT - (rows - 1) * divider) / rows;
    y = (SCREENHEIGHT - (rows * h + (rows - 1) * divider)) / 2;

    for (row = 0, i = 0; row < rows; row++)
    {
        lr_splitview_t cells[LR_MAXSPLITVIEWS];
        const int cols = rowviews[row];
        int col;

        SplitRow(cells, cols, 0, SCREENWIDTH, y + row * (h + divider), h);

        for (col = 0; col < cols; col++)
        {
            // eight players head-to-head: the middle for the faces
            if (grid->headtohead && rows == 3 && row == 1 && col == 1)
            {
                grid->center = cells[col];
                continue;
            }

            views[i] = cells[col];
            grid->cols[i] = cols;
            i++;
        }
    }

    return i;
}

