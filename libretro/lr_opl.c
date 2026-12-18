//
// AYCDoom - libretro port of Crispy Doom
//
// OPL driver for the opl/ library: software OPL3 emulation (Nuked OPL3)
// whose output is mixed into the libretro audio stream. Port of
// opl/opl_sdl.c without threads: the music callbacks are invoked while
// the audio for each frame is generated, at their exact sample position.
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

#include "opl3.h"
#include "opl.h"
#include "opl_internal.h"
#include "opl_queue.h"

#include "lr_private.h"

typedef struct
{
    unsigned int rate;        // Number of times the timer is advanced per sec.
    unsigned int enabled;     // Non-zero if timer is enabled.
    unsigned int value;       // Last value that was set.
    uint64_t expire_time;     // Calculated time that timer will expire.
} opl_timer_t;

static boolean opl_initialized = false;

// Queue of callbacks waiting to be invoked.
static opl_callback_queue_t *callback_queue;

// Current time, in us since startup. It is derived from the number of
// samples generated at the current sample rate, plus a base that absorbs
// sample rate changes and OPL_Delay() calls.
static uint64_t current_time;
static uint64_t time_base;
static uint64_t samples_since_base;
static unsigned int mixing_freq;

// If non-zero, playback is currently paused.
static int opl_paused;

// Time offset (in us) due to the fact that callbacks
// were previously paused.
static uint64_t pause_offset;

// OPL software emulator structure.
static opl3_chip opl_chip;

// Register number that was written.
static int register_num = 0;

// Timers; the emulator does not do timer stuff itself.
static opl_timer_t timer1 = { 12500, 0, 0, 0 };
static opl_timer_t timer2 = { 3125, 0, 0, 0 };

static void UpdateCurrentTime(void)
{
    current_time = time_base
                 + (samples_since_base * OPL_SECOND) / mixing_freq;
}

// Invoke all callbacks that are due at the current time.
static void RunCallbacks(void)
{
    opl_callback_t callback;
    void *callback_data;

    while (!OPL_Queue_IsEmpty(callback_queue)
        && current_time >= OPL_Queue_Peek(callback_queue) + pause_offset)
    {
        if (!OPL_Queue_Pop(callback_queue, &callback, &callback_data))
        {
            break;
        }

        callback(callback_data);
    }
}

// Advance time by the specified number of samples, invoking any
// callback functions as appropriate.
static void AdvanceTime(unsigned int nsamples)
{
    uint64_t old_time = current_time;

    samples_since_base += nsamples;
    UpdateCurrentTime();

    if (opl_paused)
    {
        pause_offset += current_time - old_time;
    }

    RunCallbacks();
}

// Mixes 'frames' stereo frames of OPL output into a 32-bit mix buffer.
void LR_OPLMix(int32_t *mix, unsigned int frames)
{
    int16_t buf[2 * 512];
    unsigned int filled = 0;

    if (!opl_initialized)
    {
        return;
    }

    while (filled < frames)
    {
        uint64_t nsamples;
        unsigned int i;

        // Work out the time until the next callback waiting in the
        // callback queue must be invoked. We can then fill the buffer
        // with this many samples.

        if (opl_paused || OPL_Queue_IsEmpty(callback_queue))
        {
            nsamples = frames - filled;
        }
        else
        {
            uint64_t next_callback_time =
                OPL_Queue_Peek(callback_queue) + pause_offset;

            if (next_callback_time <= current_time)
            {
                nsamples = 0;
            }
            else
            {
                nsamples = (next_callback_time - current_time) * mixing_freq;
                nsamples = (nsamples + OPL_SECOND - 1) / OPL_SECOND;
            }

            if (nsamples > frames - filled)
            {
                nsamples = frames - filled;
            }
        }

        if (nsamples > 512)
        {
            nsamples = 512;
        }

        OPL3_GenerateStream(&opl_chip, buf, (uint32_t) nsamples);

        for (i = 0; i < 2 * nsamples; ++i)
        {
            mix[2 * filled + i] += buf[i];
        }

        filled += (unsigned int) nsamples;

        // Invoke callbacks for this point in time.
        AdvanceTime((unsigned int) nsamples);
    }
}

// OPL_Delay(): there is no other thread to wait for, so time simply
// moves forward (used by the OPL detection sequence at startup).
void LR_OPLDelay(uint64_t us)
{
    if (!opl_initialized)
    {
        return;
    }

    time_base += us;
    UpdateCurrentTime();
    RunCallbacks();
}

void LR_OPLSetSampleRate(unsigned int rate)
{
    if (!opl_initialized || rate == mixing_freq || rate == 0)
    {
        return;
    }

    // Fold the elapsed time into the base, then change the rate of the
    // emulator's output resampler (without resetting the chip).
    time_base = current_time;
    samples_since_base = 0;
    mixing_freq = rate;

    opl_chip.rateratio = (int32_t) (((uint64_t) rate << 10) / 49716);
    opl_chip.samplecnt = 0;
}

static int OPL_LR_Init(unsigned int port_base)
{
    (void) port_base;

    opl_paused = 0;
    pause_offset = 0;

    callback_queue = OPL_Queue_Create();
    current_time = 0;
    time_base = 0;
    samples_since_base = 0;

    mixing_freq = LR_SoundGetSampleRate();

    OPL3_Reset(&opl_chip, mixing_freq);

    timer1.enabled = timer2.enabled = 0;
    register_num = 0;

    opl_initialized = true;

    return 1;
}

static void OPL_LR_Shutdown(void)
{
    if (opl_initialized)
    {
        OPL_Queue_Destroy(callback_queue);
        callback_queue = NULL;
        opl_initialized = false;
    }
}

static unsigned int OPL_LR_PortRead(opl_port_t port)
{
    unsigned int result = 0;

    if (port == OPL_REGISTER_PORT_OPL3)
    {
        return 0xff;
    }

    if (timer1.enabled && current_time > timer1.expire_time)
    {
        result |= 0x80;   // Either have expired
        result |= 0x40;   // Timer 1 has expired
    }

    if (timer2.enabled && current_time > timer2.expire_time)
    {
        result |= 0x80;   // Either have expired
        result |= 0x20;   // Timer 2 has expired
    }

    return result;
}

static void OPLTimer_CalculateEndTime(opl_timer_t *timer)
{
    int tics;

    // If the timer is enabled, calculate the time when the timer
    // will expire.

    if (timer->enabled)
    {
        tics = 0x100 - timer->value;
        timer->expire_time = current_time
                           + ((uint64_t) tics * OPL_SECOND) / timer->rate;
    }
}

static void WriteRegister(unsigned int reg_num, unsigned int value)
{
    switch (reg_num)
    {
        case OPL_REG_TIMER1:
            timer1.value = value;
            OPLTimer_CalculateEndTime(&timer1);
            break;

        case OPL_REG_TIMER2:
            timer2.value = value;
            OPLTimer_CalculateEndTime(&timer2);
            break;

        case OPL_REG_TIMER_CTRL:
            if (value & 0x80)
            {
                timer1.enabled = 0;
                timer2.enabled = 0;
            }
            else
            {
                if ((value & 0x40) == 0)
                {
                    timer1.enabled = (value & 0x01) != 0;
                    OPLTimer_CalculateEndTime(&timer1);
                }

                if ((value & 0x20) == 0)
                {
                    timer2.enabled = (value & 0x02) != 0;
                    OPLTimer_CalculateEndTime(&timer2);
                }
            }

            break;

        default:
            OPL3_WriteRegBuffered(&opl_chip, (uint16_t) reg_num,
                                  (uint8_t) value);
            break;
    }
}

static void OPL_LR_PortWrite(opl_port_t port, unsigned int value)
{
    if (port == OPL_REGISTER_PORT)
    {
        register_num = value;
    }
    else if (port == OPL_REGISTER_PORT_OPL3)
    {
        register_num = value | 0x100;
    }
    else if (port == OPL_DATA_PORT)
    {
        WriteRegister(register_num, value);
    }
}

static void OPL_LR_SetCallback(uint64_t us, opl_callback_t callback,
                               void *data)
{
    OPL_Queue_Push(callback_queue, callback, data,
                   current_time - pause_offset + us);
}

static void OPL_LR_ClearCallbacks(void)
{
    OPL_Queue_Clear(callback_queue);
}

// Callbacks only ever run on the main thread, from LR_OPLMix(), so no
// locking is needed.
static void OPL_LR_Lock(void)
{
}

static void OPL_LR_Unlock(void)
{
}

static void OPL_LR_SetPaused(int paused)
{
    opl_paused = paused;
}

static void OPL_LR_AdjustCallbacks(float factor)
{
    OPL_Queue_AdjustCallbacks(callback_queue, current_time, factor);
}

opl_driver_t opl_libretro_driver =
{
    "libretro",
    OPL_LR_Init,
    OPL_LR_Shutdown,
    OPL_LR_PortRead,
    OPL_LR_PortWrite,
    OPL_LR_SetCallback,
    OPL_LR_ClearCallbacks,
    OPL_LR_Lock,
    OPL_LR_Unlock,
    OPL_LR_SetPaused,
    OPL_LR_AdjustCallbacks,
};
