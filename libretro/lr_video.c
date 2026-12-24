//
// AYCDoom - libretro port of Crispy Doom
//
// Video implementation (replaces src/i_video.c).
//
// The game renders into I_VideoBuffer exactly as it does with SDL. On
// I_FinishUpdate() the buffer is converted to XRGB8888 and kept until
// retro_run() hands it to the frontend. Scaling, aspect ratio and
// filtering are left to the frontend: the core only reports the correct
// geometry, including Doom's non-square pixels when aspect ratio
// correction is enabled.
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

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "crispy.h"
#include "deh_str.h"
#include "doomtype.h"
#include "i_system.h"
#include "i_timer.h"
#include "i_video.h"
#include "m_argv.h"
#include "m_config.h"
#include "m_misc.h"
#include "tables.h"
#include "v_diskicon.h"
#include "v_video.h"
#include "w_wad.h"
#include "z_zone.h"

#include "lr_private.h"

int SCREENWIDTH, SCREENHEIGHT, SCREENHEIGHT_4_3;
int NONWIDEWIDTH; // [crispy] non-widescreen SCREENWIDTH
int WIDESCREENDELTA; // [crispy] horizontal widescreen offset

// Configuration variables of the SDL build. Most of them have no meaning
// in a libretro core, but they are still bound to the configuration file
// so that a config shared with the SDL build keeps its values.

int usemouse = 1;
char *video_driver = "";
char *window_position = "center";
int video_display = 0;
int window_width = 800;
int window_height = 600;
int fullscreen_width = 0, fullscreen_height = 0;
static int max_scaling_buffer_pixels = 16000000;
int fullscreen = true;
int aspect_ratio_correct = true;
int smooth_pixel_scaling = true;
int integer_scaling = false;
int vga_porch_flash = false;
int force_software_renderer = false;
static int startup_delay = 1000;
static int grabmouse = true;
int png_screenshots = 1; // [crispy]

// The screen buffer that the game draws to.
pixel_t *I_VideoBuffer = NULL;

boolean screensaver_mode = false;
boolean screenvisible = true;
static boolean display_fps_dots;
static boolean noblit;
int usegamma = 0;

// Joystic/gamepad hysteresis
unsigned int joywait = 0;

// [AM] Fractional part of the current tic, in the half-open
//      range of [0.0, 1.0).  Used for interpolation.
fixed_t fractionaltic;

// [crispy] intermediate gamma levels
byte gamma2table[18][256];

static boolean initialized = false;

// Frame handed to the frontend (XRGB8888).
static uint32_t *out_buffer = NULL;
static unsigned out_width, out_height;
static boolean frame_ready = false;
static boolean frame_valid = false;
static boolean geometry_changed = false;

#ifndef CRISPY_TRUECOLOR
typedef struct
{
    byte r, g, b;
} lr_color_t;

static lr_color_t palette[256];
static uint32_t palette_xrgb[256];
static boolean palette_to_set;

// The palette as the game gave it, before gamma correction.
static byte game_palette[256 * 3];
static boolean have_game_palette;
#else
// Colored "panes" blended over the screen for the damage, item pickup and
// radiation suit effects (the SDL build uses translucent textures).
static uint32_t pane_color;
static int pane_alpha;
static boolean pane_active;
#endif

static const float gammalevels[9] =
{
    // Darker
    0.50f, 0.55f, 0.60f, 0.65f, 0.70f, 0.75f, 0.80f, 0.85f, 0.90f,
};

void I_SetGammaTable(void)
{
    int i, j, k;

    for (i = 0; i < 9; ++i)
    {
        for (j = 0; j < 256; ++j)
        {
            gamma2table[i][j] = (byte)(pow(j / 255.0, 1.0 / gammalevels[i]) * 255.0 + 0.5);
        }
    }

    // [crispy] 5 original gamma levels
    for (i = 9, k = 0; i < 18 && k < 5; i += 2, k++)
    {
        memcpy(gamma2table[i], gammatable[k], 256);
    }

    // [crispy] 4 intermediate gamma levels
    for (i = 10, k = 0; i < 18 && k < 4; i += 2, k++)
    {
        for (j = 0; j < 256; j++)
        {
            gamma2table[i][j] = (gammatable[k][j] + gammatable[k + 1][j]) / 2;
        }
    }
}

#ifndef CRISPY_TRUECOLOR

void I_SetPalette(byte *doompalette)
{
    int i;

    if (doompalette != game_palette)
    {
        memcpy(game_palette, doompalette, sizeof(game_palette));
        have_game_palette = true;
    }

    for (i = 0; i < 256; ++i)
    {
        // Zero out the bottom two bits of each channel - the PC VGA
        // controller only supports 6 bits of accuracy.

        // [crispy] intermediate gamma levels
        palette[i].r = gamma2table[crispy->gamma][*doompalette++] & ~3;
        palette[i].g = gamma2table[crispy->gamma][*doompalette++] & ~3;
        palette[i].b = gamma2table[crispy->gamma][*doompalette++] & ~3;
    }

    palette_to_set = true;
}

// [AYCDoom] The game's palette again, at crispy->gamma's level (Gamma
// Correction): the damage and pickup tints stay.
void I_LR_ReapplyPalette(void)
{
    if (have_game_palette)
    {
        I_SetPalette(game_palette);
    }
}

// Given an RGB value, find the closest matching palette index.

int I_GetPaletteIndex(int r, int g, int b)
{
    int best, best_diff, diff;
    int i;

    best = 0; best_diff = INT_MAX;

    for (i = 0; i < 256; ++i)
    {
        diff = (r - palette[i].r) * (r - palette[i].r)
             + (g - palette[i].g) * (g - palette[i].g)
             + (b - palette[i].b) * (b - palette[i].b);

        if (diff < best_diff)
        {
            best = i;
            best_diff = diff;
        }

        if (diff == 0)
        {
            break;
        }
    }

    return best;
}

#else // CRISPY_TRUECOLOR

const pixel_t I_MapRGB(const uint8_t r, const uint8_t g, const uint8_t b)
{
    return 0xff000000u | ((uint32_t) r << 16) | ((uint32_t) g << 8) | b;
}

static void SetPane(uint8_t r, uint8_t g, uint8_t b, int alpha)
{
    pane_color = I_MapRGB(r, g, b);
    pane_alpha = alpha;
    pane_active = alpha > 0;
}

// The pane of one of PLAYPAL's palettes (alpha 0: none).
static void PaneFor(int palette, uint32_t *color, int *alpha)
{
    switch (palette)
    {
        case 0:
            *color = 0;
            *alpha = 0;
            break;
        case 1: case 2: case 3: case 4:
        case 5: case 6: case 7: case 8:
            *color = I_MapRGB(0xff, 0x00, 0x00);
            *alpha = 0xff * palette / 9;
            break;
        case 9: case 10: case 11: case 12:
            *color = I_MapRGB(0xd7, 0xba, 0x45);
            *alpha = 0xff * (palette - 8) / 8;
            break;
        case 13:
            *color = I_MapRGB(0x00, 0xff, 0x00);
            *alpha = 0xff * 125 / 1000;
            break;
        // Hexen's own panes (as Crispy Hexen's i_video.c): poison, frozen,
        // the Wraithverge and the Bloodscourge
        // https://doomwiki.org/wiki/PLAYPAL#Hexen
        case 14: case 15: case 16: case 17:
        case 18: case 19: case 20:
            {
                static const int alphas[] = { 0x33, 0x4c, 0x66, 0x7f,
                                              0x99, 0xb2, 0xcc };

                *color = I_MapRGB(0x2c, 0x5c, 0x24);
                *alpha = alphas[palette - 14];
            }
            break;
        case 21:
            *color = I_MapRGB(0x00, 0x00, 0xe0);
            *alpha = 0x80;
            break;
        case 22: case 23: case 24:
            {
                static const int alphas[] = { 0x7f, 0x6a, 0x34 };

                *color = I_MapRGB(0x82, 0x82, 0x82);
                *alpha = alphas[palette - 22];
            }
            break;
        case 25: case 26: case 27:
            {
                static const int alphas[] = { 0x7f, 0x60, 0x48 };

                *color = I_MapRGB(0x96, 0x6e, 0x00);
                *alpha = alphas[palette - 25];
            }
            break;
        default:
            I_Error("Unknown palette: %d!\n", palette);
            break;
    }
}

void I_SetPalette(int palette)
{
    uint32_t color;
    int alpha;

    PaneFor(palette, &color, &alpha);

    if (alpha > 0)
    {
        SetPane((color >> 16) & 0xff, (color >> 8) & 0xff, color & 0xff, alpha);
    }
    else
    {
        pane_active = false;
    }
}

#endif // CRISPY_TRUECOLOR

void I_SetWindowTitle(const char *title)
{
    (void) title;
}

void I_InitWindowTitle(void)
{
}

void I_RegisterWindowIcon(const unsigned int *icon, int width, int height)
{
    (void) icon;
    (void) width;
    (void) height;
}

void I_InitWindowIcon(void)
{
}

void I_SetGrabMouseCallback(grabmouse_callback_t func)
{
    (void) func;
}

void I_DisplayFPSDots(boolean dots_on)
{
    display_fps_dots = dots_on;
}

void I_CheckIsScreensaver(void)
{
}

void I_GetWindowPosition(int *x, int *y, int w, int h)
{
    (void) w;
    (void) h;
    *x = 0;
    *y = 0;
}

void I_GraphicsCheckCommandLine(void)
{
    //!
    // @category video
    // @vanilla
    //
    // Disable blitting the screen.
    //

    noblit = M_CheckParm("-noblit");
}

void I_StartFrame(void)
{
}

void I_UpdateNoBlit(void)
{
}

void I_BeginRead(void)
{
}

void I_UpdateFracTic(void) // [crispy]
{
    // [AM] Figure out how far into the current tic we're in as a fixed_t.
    fractionaltic = I_GetFracRealTime();
}

// [crispy] the frontend owns vsync
void I_ToggleVsync(void)
{
}

// [crispy] re-calculate SCREENWIDTH, SCREENHEIGHT, NONWIDEWIDTH and
// WIDESCREENDELTA. "Match screen" has no meaning without a window, so it
// is treated like 16:9, the most common display shape.
void I_GetScreenDimensions(void)
{
    int w = 16, h = 9;
    int ah;

    SCREENWIDTH = ORIGWIDTH << crispy->hires;
    SCREENHEIGHT = ORIGHEIGHT << crispy->hires;

    NONWIDEWIDTH = SCREENWIDTH;

    ah = (aspect_ratio_correct == 1) ? (6 * SCREENHEIGHT / 5) : SCREENHEIGHT;

    // [crispy] widescreen rendering makes no sense without aspect ratio correction
    if (crispy->widescreen && aspect_ratio_correct == 1)
    {
        switch (crispy->widescreen)
        {
            case RATIO_16_10:
                w = 16;
                h = 10;
                break;
            case RATIO_16_9:
            case RATIO_MATCH_SCREEN:
                w = 16;
                h = 9;
                break;
            case RATIO_21_9:
                w = 21;
                h = 9;
                break;
            case RATIO_3_2:
                w = 3;
                h = 2;
                break;
            default:
                break;
        }

        SCREENWIDTH = w * ah / h;
        // [crispy] make sure SCREENWIDTH is an integer multiple of 4 ...
        SCREENWIDTH = (SCREENWIDTH + (crispy->hires ? 0 : 3)) & (int)~3;
        // [crispy] ... but never exceeds MAXWIDTH (array size!)
        SCREENWIDTH = MIN(SCREENWIDTH, MAXWIDTH);
    }

    WIDESCREENDELTA = ((SCREENWIDTH - NONWIDEWIDTH) >> crispy->hires) / 2;
}

static void AllocateBuffers(void)
{
    if (out_buffer == NULL)
    {
        out_buffer = calloc(MAXWIDTH * MAXHEIGHT, sizeof(*out_buffer));

        if (out_buffer == NULL)
        {
            I_Error("Unable to allocate the output frame buffer");
        }
    }

    free(I_VideoBuffer);
    I_VideoBuffer = calloc(SCREENWIDTH * SCREENHEIGHT, sizeof(*I_VideoBuffer));

    if (I_VideoBuffer == NULL)
    {
        I_Error("Unable to allocate the screen buffer");
    }

    V_RestoreBuffer();
}

void I_InitGraphics(void)
{
#ifndef CRISPY_TRUECOLOR
    byte *doompal;
#endif

    // [crispy] run-time variable high-resolution rendering
    I_GetScreenDimensions();

    // [crispy] (re-)initialize resolution-agnostic patch drawing
    V_Init();

    SCREENHEIGHT_4_3 = (aspect_ratio_correct == 1) ? 6 * SCREENHEIGHT / 5
                                                   : SCREENHEIGHT;

    AllocateBuffers();

#ifndef CRISPY_TRUECOLOR
    doompal = W_CacheLumpName(DEH_String("PLAYPAL"), PU_CACHE);
    I_SetPalette(doompal);
#endif

    out_width = SCREENWIDTH;
    out_height = SCREENHEIGHT;
    frame_ready = false;
    frame_valid = false;
    geometry_changed = true;

    initialized = true;

    // Call I_ShutdownGraphics on quit

    I_AtExit(I_ShutdownGraphics, true);
}

// [crispy] re-initialize only the parts of the rendering stack that are
// really necessary
void I_ReInitGraphics(int reinit)
{
    if (reinit & REINIT_FRAMEBUFFERS)
    {
        I_GetScreenDimensions();

        // [crispy] re-initialize resolution-agnostic patch drawing
        V_Init();

        AllocateBuffers();
    }

    if (reinit & (REINIT_FRAMEBUFFERS | REINIT_ASPECTRATIO))
    {
        SCREENHEIGHT_4_3 = (aspect_ratio_correct == 1) ? 6 * SCREENHEIGHT / 5
                                                       : SCREENHEIGHT;
        geometry_changed = true;
    }

#ifndef CRISPY_TRUECOLOR
    palette_to_set = true;
#endif
}

void I_ShutdownGraphics(void)
{
    if (!initialized)
    {
        return;
    }

    initialized = false;
    frame_ready = false;
    frame_valid = false;

    free(I_VideoBuffer);
    I_VideoBuffer = NULL;
    free(out_buffer);
    out_buffer = NULL;
}

// [AYCDoom] the views of a split screen and their palettes
static i_viewpalette_t view_palettes[I_MAX_VIEWPALETTES];
static int num_view_palettes;

void I_SetViewPalettes(const i_viewpalette_t *views, int count)
{
    int i;

    num_view_palettes = 0;

    for (i = 0; i < count && i < I_MAX_VIEWPALETTES; i++)
    {
        i_viewpalette_t v = views[i];

        // inside the screen
        if (v.x < 0) { v.w += v.x; v.x = 0; }
        if (v.y < 0) { v.h += v.y; v.y = 0; }
        if (v.x + v.w > SCREENWIDTH) v.w = SCREENWIDTH - v.x;
        if (v.y + v.h > SCREENHEIGHT) v.h = SCREENHEIGHT - v.y;

        // (PLAYPAL's palettes: DOOM's 14, Heretic's 13, Hexen's 28)
        if (v.w > 0 && v.h > 0 && v.palette > 0 && v.palette <= 27)
        {
            view_palettes[num_view_palettes++] = v;
        }
    }
}

// The views of a split screen that have a palette of their own, converted
// again with it.
static void ConvertViews(void)
{
    int n;

    for (n = 0; n < num_view_palettes; n++)
    {
        const i_viewpalette_t *const v = &view_palettes[n];
        int x, y;
#ifndef CRISPY_TRUECOLOR
        uint32_t xrgb[256];
        const byte *pal = (const byte *) W_CacheLumpName(DEH_String("PLAYPAL"),
                                                         PU_CACHE)
                        + v->palette * 768;
        int i;

        for (i = 0; i < 256; ++i, pal += 3)
        {
            xrgb[i] = ((uint32_t) (gamma2table[crispy->gamma][pal[0]] & ~3) << 16)
                    | ((uint32_t) (gamma2table[crispy->gamma][pal[1]] & ~3) << 8)
                    | (gamma2table[crispy->gamma][pal[2]] & ~3);
        }

        for (y = v->y; y < v->y + v->h; ++y)
        {
            const pixel_t *src = I_VideoBuffer + y * SCREENWIDTH + v->x;
            uint32_t *dest = out_buffer + y * SCREENWIDTH + v->x;

            for (x = 0; x < v->w; ++x)
            {
                dest[x] = xrgb[src[x]];
            }
        }
#else
        uint32_t color;
        int alpha;
        uint32_t a, ia, pr, pg, pb;

        PaneFor(v->palette, &color, &alpha);

        a = alpha;
        ia = 255 - alpha;
        pr = (color >> 16) & 0xff;
        pg = (color >> 8) & 0xff;
        pb = color & 0xff;

        for (y = v->y; y < v->y + v->h; ++y)
        {
            const pixel_t *src = I_VideoBuffer + y * SCREENWIDTH + v->x;
            uint32_t *dest = out_buffer + y * SCREENWIDTH + v->x;

            for (x = 0; x < v->w; ++x)
            {
                const uint32_t c = src[x];
                const uint32_t r = (((c >> 16) & 0xff) * ia + pr * a) / 255;
                const uint32_t g = (((c >> 8) & 0xff) * ia + pg * a) / 255;
                const uint32_t b = ((c & 0xff) * ia + pb * a) / 255;

                dest[x] = (r << 16) | (g << 8) | b;
            }
        }
#endif
    }
}

static void ConvertFrame(void)
{
    const unsigned count = SCREENWIDTH * SCREENHEIGHT;
    unsigned i;

#ifndef CRISPY_TRUECOLOR
    if (palette_to_set)
    {
        for (i = 0; i < 256; ++i)
        {
            palette_xrgb[i] = ((uint32_t) palette[i].r << 16)
                            | ((uint32_t) palette[i].g << 8)
                            | palette[i].b;
        }

        palette_to_set = false;
    }

    for (i = 0; i < count; ++i)
    {
        out_buffer[i] = palette_xrgb[I_VideoBuffer[i]];
    }
#else
    if (pane_active)
    {
        const uint32_t a = pane_alpha, ia = 255 - pane_alpha;
        const uint32_t pr = (pane_color >> 16) & 0xff;
        const uint32_t pg = (pane_color >> 8) & 0xff;
        const uint32_t pb = pane_color & 0xff;

        for (i = 0; i < count; ++i)
        {
            const uint32_t c = I_VideoBuffer[i];
            const uint32_t r = (((c >> 16) & 0xff) * ia + pr * a) / 255;
            const uint32_t g = (((c >> 8) & 0xff) * ia + pg * a) / 255;
            const uint32_t b = ((c & 0xff) * ia + pb * a) / 255;

            out_buffer[i] = (r << 16) | (g << 8) | b;
        }
    }
    else
    {
        for (i = 0; i < count; ++i)
        {
            out_buffer[i] = I_VideoBuffer[i] & 0x00ffffffu;
        }
    }
#endif

    ConvertViews();

    out_width = SCREENWIDTH;
    out_height = SCREENHEIGHT;
}

void I_FinishUpdate(void)
{
    static int lasttic;
    int tics;
    int i;

    if (!initialized || noblit)
    {
        return;
    }

    // draws little dots on the bottom of the screen

    if (display_fps_dots)
    {
        i = I_GetTime();
        tics = i - lasttic;
        lasttic = i;
        if (tics > 20) tics = 20;

        for (i = 0; i < tics * 4; i += 4)
#ifndef CRISPY_TRUECOLOR
            I_VideoBuffer[(SCREENHEIGHT - 1) * SCREENWIDTH + i] = 0xff;
#else
            I_VideoBuffer[(SCREENHEIGHT - 1) * SCREENWIDTH + i] = I_MapRGB(0xff, 0xff, 0xff);
#endif
        for ( ; i < 20 * 4; i += 4)
#ifndef CRISPY_TRUECOLOR
            I_VideoBuffer[(SCREENHEIGHT - 1) * SCREENWIDTH + i] = 0x0;
#else
            I_VideoBuffer[(SCREENHEIGHT - 1) * SCREENWIDTH + i] = I_MapRGB(0, 0, 0);
#endif
    }

    // [crispy] [AM] Real FPS counter, measured on the virtual clock: it
    // shows the frame rate the core produces for the frontend.
    {
        static int lastmili;
        static int fpscount;
        int mili;

        fpscount++;

        i = I_GetTimeMS();
        mili = i - lastmili;

        // Update FPS counter every second
        if (mili >= 1000 || mili < 0)
        {
            crispy->fps = mili > 0 ? (fpscount * 1000) / mili : 0;
            fpscount = 0;
            lastmili = i;
        }
    }

    // Draw disk icon before blit, if necessary.
    V_DrawDiskIcon();

    ConvertFrame();
    frame_ready = true;
    frame_valid = true;

    // Restore background and undo the disk indicator, if it was drawn.
    V_RestoreDiskBackground();
}

void I_ReadScreen(pixel_t *scr)
{
    memcpy(scr, I_VideoBuffer, SCREENWIDTH * SCREENHEIGHT * sizeof(*scr));
}

// [crispy] screenshots are taken by the frontend
void I_RenderReadPixels(byte **data, int *w, int *h, int *p)
{
    *data = NULL;
    *w = *h = *p = 0;
}

// Bind all variables controlling video options into the configuration
// file system.
void I_BindVideoVariables(void)
{
    M_BindIntVariable("use_mouse",                 &usemouse);
    M_BindIntVariable("fullscreen",                &fullscreen);
    M_BindIntVariable("video_display",             &video_display);
    M_BindIntVariable("aspect_ratio_correct",      &aspect_ratio_correct);
    M_BindIntVariable("integer_scaling",           &integer_scaling);
    M_BindIntVariable("smooth_pixel_scaling",      &smooth_pixel_scaling);
    M_BindIntVariable("vga_porch_flash",           &vga_porch_flash);
    M_BindIntVariable("startup_delay",             &startup_delay);
    M_BindIntVariable("fullscreen_width",          &fullscreen_width);
    M_BindIntVariable("fullscreen_height",         &fullscreen_height);
    M_BindIntVariable("force_software_renderer",   &force_software_renderer);
    M_BindIntVariable("max_scaling_buffer_pixels", &max_scaling_buffer_pixels);
    M_BindIntVariable("window_width",              &window_width);
    M_BindIntVariable("window_height",             &window_height);
    M_BindIntVariable("grabmouse",                 &grabmouse);
    M_BindStringVariable("video_driver",           &video_driver);
    M_BindStringVariable("window_position",        &window_position);
    M_BindIntVariable("usegamma",                  &usegamma);
    M_BindIntVariable("png_screenshots",           &png_screenshots);
}

//
// Interface used by libretro.c
//

void LR_VideoGetMaxSize(unsigned *width, unsigned *height)
{
    *width = MAXWIDTH;
    *height = MAXHEIGHT;
}

void LR_VideoGetGeometry(struct retro_game_geometry *geom)
{
    unsigned max_w, max_h;
    unsigned w = initialized ? (unsigned) SCREENWIDTH : ORIGWIDTH << crispy->hires;
    unsigned h = initialized ? (unsigned) SCREENHEIGHT : ORIGHEIGHT << crispy->hires;

    if (!initialized)
    {
        // Called before I_InitGraphics: compute what it will produce.
        I_GetScreenDimensions();
        w = SCREENWIDTH;
        h = SCREENHEIGHT;
    }

    LR_VideoGetMaxSize(&max_w, &max_h);

    geom->base_width = w;
    geom->base_height = h;
    geom->max_width = max_w;
    geom->max_height = max_h;

    // Doom's 320x200 mode was shown on 4:3 screens, so every pixel is
    // 1.2 times taller than wide. With correction disabled, pixels are
    // square.
    if (aspect_ratio_correct == 1)
    {
        geom->aspect_ratio = (float) w / ((float) h * 1.2f);
    }
    else
    {
        geom->aspect_ratio = (float) w / (float) h;
    }
}

void LR_VideoShowPicture(const byte *pixels, int width, int height,
                         const uint32_t *colors)
{
    const int fw = SCREENWIDTH;
    const int fh = SCREENHEIGHT;
    // (the frame's pixels are 1.2 times taller than wide with the aspect
    // ratio correction)
    const int pw = MIN(fw, aspect_ratio_correct == 1 ? fh * 8 / 5
                                                     : fh * 4 / 3);
    const int x0 = (fw - pw) / 2;
    int x, y;

    if (out_buffer == NULL || pw <= 0)
    {
        return;
    }

    for (y = 0; y < fh; ++y)
    {
        const byte *const src = pixels + (y * height / fh) * width;
        uint32_t *const dest = out_buffer + y * fw;

        for (x = 0; x < fw; ++x)
        {
            dest[x] = x < x0 || x >= x0 + pw
                    ? 0 : colors[src[(x - x0) * width / pw]];
        }
    }

    out_width = fw;
    out_height = fh;
    frame_ready = true;
    frame_valid = true;
}

boolean LR_VideoGeometryChanged(void)
{
    boolean result = geometry_changed;

    geometry_changed = false;
    return result;
}

boolean LR_VideoTakeFrame(const uint32_t **pixels, unsigned *width,
                          unsigned *height, size_t *pitch)
{
    if (!frame_ready || out_buffer == NULL)
    {
        return false;
    }

    frame_ready = false;
    *pixels = out_buffer;
    *width = out_width;
    *height = out_height;
    *pitch = out_width * sizeof(*out_buffer);
    return true;
}

boolean LR_VideoLastFrame(const uint32_t **pixels, unsigned *width,
                          unsigned *height, size_t *pitch)
{
    if (!frame_valid || out_buffer == NULL)
    {
        return false;
    }

    *pixels = out_buffer;
    *width = out_width;
    *height = out_height;
    *pitch = out_width * sizeof(*out_buffer);
    return true;
}
