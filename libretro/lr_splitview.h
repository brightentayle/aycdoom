//
// AYCDoom: the places of the views on a split screen (lr_splitview.c),
// the same in every game that has one (DOOM's d_split.c; Heretic's,
// Hexen's and Strife's lr_split.c).
//

#ifndef LR_SPLITVIEW_H
#define LR_SPLITVIEW_H

#include "lr_game.h"

// The views of a split screen: their number, at most (MAXSPLITVIEWS of
// DOOM's r_main.h).
#define LR_MAXSPLITVIEWS 16

// A view on the screen, in pixels.
typedef struct
{
    int x, y, w, h;
} lr_splitview_t;

// The views of the players on the screen (two players: the screen split
// horizontally or vertically, layout2p; three: player 1 on the top half,
// players 2 and 3 on the quarters below; four: a quarter each; five to
// sixteen: a grid of views as near Doom's shape as can be), and the gaps
// between them (the dividers, up to two; *numgaps -1: the screen is to be
// cleared under the views). Returns the number of views.
int LR_SplitViews(int numviews, lr_split_layout_t layout2p,
                  lr_splitview_t *views, lr_splitview_t *gaps, int *numgaps);

// DOOM's views: rows across the whole screen, the screen cleared to black
// under them.
typedef struct
{
    // the 2P, 3P, 4P and 8P Screen Layouts
    lr_split_layout_t layout2p, layout3p, layout4p, layout8p;
} lr_split_layouts_t;

typedef struct
{
    int rows;                       // rows of views
    int cols[LR_MAXSPLITVIEWS];     // the views in the row of each view
    boolean headtohead;             // the faces in the middle of the screen
    lr_splitview_t center;          // eight players head-to-head: the
                                    // middle of the screen, the faces' place
} lr_splitgrid_t;

// Two players: above each other (layout2p horizontal) or side by side;
// three: player 1 on the top half and the others below, or three columns;
// four: a quarter each (horizontal or head-to-head) or four columns; five
// to eight players: two rows (eight head-to-head: three rows of three, the
// middle left to the faces); nine to fifteen: three rows; sixteen: four.
// The players in reading order, the rows with fewer views at the top.
// Returns the number of views.
int LR_SplitGridViews(int numviews, const lr_split_layouts_t *layouts,
                      lr_splitview_t *views, lr_splitgrid_t *grid);

#endif
