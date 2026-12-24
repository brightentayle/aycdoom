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

#endif
