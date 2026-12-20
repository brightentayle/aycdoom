//
// AYCDoom - libretro port of Crispy Doom
//
// Frame limiter.
//
// Game time advances by one frame (1/fps seconds, the Framerate Limit option)
// each time the frontend runs the core, so the game speed is the rate at
// which the frontend calls retro_run(). Normally the frontend holds that
// rate itself, through VSync or audio synchronization. When it does not
// (both turned off, or no audio output), the game would run as fast as the
// machine allows; this limiter then sleeps to hold the selected framerate.
//
// Whether the frontend throttles is found out in two ways:
//
//  * RETRO_ENVIRONMENT_GET_THROTTLE_STATE, when the frontend reports that
//    it is not throttling at all, or that it is fast-forwarding, rewinding
//    or stepping frames (then the core must not hold it back);
//
//  * by measuring how long the frontend takes between two calls, leaving
//    out the time the limiter itself slept. When the frontend comes back
//    much sooner than one frame period, nothing is holding it.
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

#include <stdint.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#else
#include <errno.h>
#include <sched.h>
#include <time.h>
#endif

#include "doomtype.h"

#include "lr_private.h"

#define NS_PER_SEC 1000000000LL

// Gaps longer than this are a stall (menu, pause, loading), not pacing.
#define MAX_SAMPLE_NS (NS_PER_SEC / 4)

static int64_t last_call_ns;     // when the previous frame started
static int64_t last_sleep_ns;    // how long the previous frame slept
static int64_t frontend_avg_ns;  // average frame period without our sleep
static int64_t deadline_ns;      // when the next frame is due, or 0

static boolean have_throttle_state = true;
static boolean have_fastforwarding = true;

#ifdef _WIN32

static boolean timer_period_set;

static int64_t RealNS(void)
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER now;

    if (freq.QuadPart == 0)
    {
        QueryPerformanceFrequency(&freq);
    }

    QueryPerformanceCounter(&now);

    return (int64_t) ((double) now.QuadPart * NS_PER_SEC / freq.QuadPart);
}

static void SleepMS(int64_t ms)
{
    // Sleep() has the granularity of the system timer, 15.6 ms unless
    // a finer period is requested.
    if (!timer_period_set)
    {
        timeBeginPeriod(1);
        timer_period_set = true;
    }

    Sleep((DWORD) ms);
}

static void YieldCPU(void)
{
    SwitchToThread();
}

#else

static int64_t RealNS(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);

    return (int64_t) ts.tv_sec * NS_PER_SEC + ts.tv_nsec;
}

static void SleepMS(int64_t ms)
{
    struct timespec ts;

    ts.tv_sec = (time_t) (ms / 1000);
    ts.tv_nsec = (long) ((ms % 1000) * 1000000L);

    while (nanosleep(&ts, &ts) != 0 && errno == EINTR)
    {
    }
}

static void YieldCPU(void)
{
    sched_yield();
}

#endif

// Sleeps until the given time: coarse sleeps first, then the last
// two milliseconds are waited out precisely.
static void SleepUntil(int64_t when_ns)
{
    int64_t left;

    while ((left = when_ns - RealNS()) > 2000000)
    {
        SleepMS((left - 2000000) / 1000000 + 1);
    }

    while (RealNS() < when_ns)
    {
        YieldCPU();
    }
}

// Returns true if the frontend asks the core to run as fast as it is
// called: fast-forward, rewind, frame stepping and slow motion are
// paced by the frontend, faster or slower than normal. *unblocked is set
// if the frontend reports that nothing throttles it.
static boolean FrontendSetsPace(boolean *unblocked)
{
    *unblocked = false;

    if (have_throttle_state)
    {
        struct retro_throttle_state state;

        if (lr_environ_cb(RETRO_ENVIRONMENT_GET_THROTTLE_STATE, &state))
        {
            switch (state.mode)
            {
                case RETRO_THROTTLE_UNBLOCKED:
                    *unblocked = true;
                    return false;

                case RETRO_THROTTLE_FRAME_STEPPING:
                case RETRO_THROTTLE_FAST_FORWARD:
                case RETRO_THROTTLE_SLOW_MOTION:
                case RETRO_THROTTLE_REWINDING:
                    return true;

                default:
                    return false;
            }
        }

        have_throttle_state = false;
    }

    if (have_fastforwarding)
    {
        bool ff = false;

        if (lr_environ_cb(RETRO_ENVIRONMENT_GET_FASTFORWARDING, &ff))
        {
            return ff;
        }

        have_fastforwarding = false;
    }

    return false;
}

void LR_LimiterReset(void)
{
    last_call_ns = 0;
    last_sleep_ns = 0;
    frontend_avg_ns = 0;
    deadline_ns = 0;
}

void LR_LimiterShutdown(void)
{
    LR_LimiterReset();
    have_throttle_state = true;
    have_fastforwarding = true;

#ifdef _WIN32
    if (timer_period_set)
    {
        timeEndPeriod(1);
        timer_period_set = false;
    }
#endif
}

// Called at the start of every retro_run(), before input is read.
void LR_LimiterFrame(void)
{
    const int64_t period = NS_PER_SEC / (int64_t) LR_TimerGetFPS();
    int64_t now = RealNS();
    boolean unblocked;
    boolean limit;

    // How long the frontend took for the last frame, our own sleep left
    // out: that is the rate the frontend would run at without us.
    if (last_call_ns != 0)
    {
        int64_t sample = now - last_call_ns - last_sleep_ns;

        if (sample >= 0 && sample < MAX_SAMPLE_NS)
        {
            if (frontend_avg_ns == 0)
            {
                frontend_avg_ns = sample;
            }
            else
            {
                frontend_avg_ns += (sample - frontend_avg_ns) / 8;
            }
        }
    }

    last_call_ns = now;
    last_sleep_ns = 0;

    if (FrontendSetsPace(&unblocked))
    {
        limit = false;
    }
    else if (unblocked)
    {
        limit = true;
    }
    else
    {
        // VSync and audio sync hold the frontend close to the core's
        // framerate (RetroArch adjusts by up to 5% to match the display);
        // more than 10% quicker means that nothing holds it.
        limit = frontend_avg_ns != 0 && frontend_avg_ns < period * 9 / 10;
    }

    if (!limit)
    {
        deadline_ns = 0;
        return;
    }

    // Start a new schedule when first limiting, and after falling
    // behind (a slow frame) instead of catching up in a burst.
    if (deadline_ns == 0 || now - deadline_ns > 2 * period
     || deadline_ns - now > 2 * period)
    {
        deadline_ns = now;
    }

    if (deadline_ns > now)
    {
        SleepUntil(deadline_ns);
        last_sleep_ns = RealNS() - now;
    }

    deadline_ns += period;
}
