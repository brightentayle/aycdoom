//
// AYCDoom - libretro port of Crispy Doom
//
// Timer implementation (replaces src/i_timer.c).
//
// The libretro frontend calls retro_run() once per output frame, so the
// game cannot measure wall-clock time: doing so would break fast-forward,
// slow-motion, pausing and frame stepping. Instead the core keeps a
// virtual clock that advances by exactly one frame duration on every
// retro_run(). Time is kept in nanoseconds, rounded up, which keeps the
// 35 Hz tic boundaries exact (at 35 fps every frame runs exactly one tic).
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

#include "doomtype.h"
#include "i_timer.h"
#include "m_fixed.h"

#include "lr_private.h"

#define NS_PER_SEC 1000000000ull

static uint64_t base_ns;       // clock value when the frame rate last changed
static uint64_t frame_count;   // frames since the frame rate last changed
static unsigned frame_rate = TICRATE;

static uint64_t NowNS(void)
{
    // Round up, so that frame N at 35 fps lands exactly on tic N.
    return base_ns + (frame_count * NS_PER_SEC + frame_rate - 1) / frame_rate;
}

void LR_TimerInit(unsigned fps)
{
    base_ns = 0;
    frame_count = 0;
    frame_rate = fps > 0 ? fps : TICRATE;
}

// Moves the clock forward to the beginning of the next tic, as if the game
// had waited for it.
void LR_TimerWaitForNextTic(void)
{
    uint64_t tic = NowNS() * TICRATE / NS_PER_SEC + 1;

    base_ns = (tic * NS_PER_SEC + TICRATE - 1) / TICRATE;
    frame_count = 0;
}

void LR_TimerSetFPS(unsigned fps)
{
    if (fps == 0 || fps == frame_rate)
    {
        return;
    }

    // Restart counting from the beginning of the next tic, so that tic
    // boundaries stay aligned to frame boundaries at the new rate.
    LR_TimerWaitForNextTic();
    frame_rate = fps;
}

unsigned LR_TimerGetFPS(void)
{
    return frame_rate;
}

void LR_TimerAdvanceFrame(void)
{
    ++frame_count;
}

//
// Interface from i_timer.h
//

int I_GetTime(void)
{
    return (int) (NowNS() * TICRATE / NS_PER_SEC);
}

int I_GetTimeMS(void)
{
    return (int) (NowNS() / 1000000ull);
}

uint64_t I_GetTimeUS(void)
{
    return NowNS() / 1000ull;
}

// Sleeping would only block the frontend; all loops of the game that
// waited for time to pass have been made non-blocking instead.
void I_Sleep(int ms)
{
    (void) ms;
}

void I_WaitVBL(int count)
{
    (void) count;
}

void I_InitTimer(void)
{
}

// [crispy] fraction of the current tic, used for frame interpolation
fixed_t I_GetFracRealTime(void)
{
    uint64_t ticfrac = (NowNS() * TICRATE) % NS_PER_SEC;

    return (fixed_t) (ticfrac * FRACUNIT / NS_PER_SEC);
}
