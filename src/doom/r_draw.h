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
//	System specific interface stuff.
//


#ifndef __R_DRAW__
#define __R_DRAW__




extern lighttable_t*	dc_colormap[2];
extern int		dc_x;
extern int		dc_yl;
extern int		dc_yh;
extern fixed_t		dc_iscale;
extern fixed_t		dc_texturemid;
extern int		dc_texheight;
extern const byte*		dc_brightmap;

// first pixel in a column
extern byte*		dc_source;		


// The span blitting interface.
// Hook in assembler or system specific BLT
//  here.
void 	R_DrawColumn (void);
void 	R_DrawColumnLow (void);

// The Spectre/Invisibility effect.
void 	R_DrawFuzzColumn (void);
void 	R_DrawFuzzColumnLow (void);

// [crispy] draw fuzz effect independent of rendering frame rate
void R_SetFuzzPosTic (void);
void R_SetFuzzPosDraw (void);

// Draw with color translation tables,
//  for player sprite rendering,
//  Green/Red/Blue/Indigo shirts.
void	R_DrawTranslatedColumn (void);
void	R_DrawTranslatedColumnLow (void);

void	R_DrawTLColumn (void);
void	R_DrawTLColumnLow (void);

void
R_VideoErase
( unsigned	ofs,
  int		count );

extern int		ds_y;
extern int		ds_x1;
extern int		ds_x2;

extern lighttable_t*	ds_colormap[2];
extern const byte*		ds_brightmap;

extern fixed_t		ds_xfrac;
extern fixed_t		ds_yfrac;
extern fixed_t		ds_xstep;
extern fixed_t		ds_ystep;

// start of a 64*64 tile image
extern byte*		ds_source;		

extern byte*		translationtables;

#ifdef __LIBRETRO__
// [AYCDoom] The translation of player color 'color' (1 to 7: players 2 to
// 8; NULL for 0, player 1's green), and a copy of a green patch in that
// color (made once).
byte *R_PlayerTranslation (int color);
#include "v_patch.h"
patch_t *R_PlayerColorPatch (const char *lumpname, int color);
#endif
extern byte*		dc_translation;


// Span blitting for rows, floor/ceiling.
// No Sepctre effect needed.
void 	R_DrawSpan (void);

// Low resolution mode, 160x200?
void 	R_DrawSpanLow (void);

void 	R_DrawSpanSolid (void);
void 	R_DrawSpanSolidLow (void);

#ifdef __LIBRETRO__
// [AYCDoom] Visuals > Textureless Walls and Sky: columns of one color,
// dc_color
extern byte		dc_color;
void 	R_DrawColumnSolid (void);
void 	R_DrawColumnSolidLow (void);
#endif

extern boolean goobers_mode;
void R_SetGoobers (boolean mode);

void
R_InitBuffer
( int		width,
  int		height );

#ifdef __LIBRETRO__
// [AYCDoom] The view drawn at x, y on the screen (a split screen view).
void R_InitBufferAt (int x, int y, int width, int height);
#endif


// Initialize color translation tables,
//  for player rendering etc.
void	R_InitTranslationTables (void);



// Rendering function.
void R_FillBackScreen (void);

#ifdef __LIBRETRO__
// [AYCDoom] Black HUD Borders: black around a shrunk view and beside a
// status bar narrower than the screen, without the bezel (BRDR_*).
extern boolean black_borders;
void R_SetBlackBorders (boolean on);
void R_FillBlack (int count, pixel_t *dest);
#endif

// If the view size is not full screen, draws a border around it.
void R_DrawViewBorder (void);



#endif
