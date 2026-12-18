//
// AYCDoom - libretro port of Crispy Doom
//
// Sound output (replaces src/i_sdlsound.c and the SDL drivers of the
// OPL and PC speaker libraries): a software mixer for the digital sound
// effects, plus the PC speaker emulation and the OPL music, all rendered
// into the libretro audio stream once per frame.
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "crispy.h"
#include "doomtype.h"
#include "deh_str.h"
#include "i_sound.h"
#include "i_system.h"
#include "m_misc.h"
#include "w_wad.h"
#include "z_zone.h"

#include "pcsound.h"
#include "pcsound_internal.h"

#include "lr_private.h"

// Variables of the SDL sound and music modules: unused here, but kept so
// that the configuration file keeps them.

int use_libsamplerate = 1;
float libsamplerate_scale = 1.0f;
char *music_pack_path = "";
char *timidity_cfg_path = "";

#ifdef _WIN32
char *winmm_midi_device = "";
int winmm_complevel = 0;
int winmm_reset_type = -1;
int winmm_reset_delay = 0;
#endif

static unsigned int output_rate = LR_SAMPLE_RATE_DEFAULT;

unsigned LR_SoundGetSampleRate(void)
{
    return output_rate;
}

// ---------------------------------------------------------------------
// Digital sound effects
// ---------------------------------------------------------------------

#define NUM_CHANNELS 16*2 // [crispy] support up to 32 sound channels

#define NORM_PITCH 127

// A sound effect converted to signed 16-bit samples, kept at its own
// sample rate: resampling (and pitch shifting) happens while mixing.
typedef struct lr_sfx_s
{
    sfxinfo_t *sfxinfo;
    int16_t *samples;
    unsigned int length;
    unsigned int rate;
    struct lr_sfx_s *next;
} lr_sfx_t;

typedef struct
{
    lr_sfx_t *sfx;      // NULL when the channel is idle
    uint64_t pos;       // position in the samples, 32.32 fixed point
    uint64_t step;      // advance per output sample, 32.32 fixed point
    int pitch;
    int left, right;    // 0-255, like Mix_SetPanning()
} channel_t;

static channel_t channels[NUM_CHANNELS];
static lr_sfx_t *cached_sounds = NULL;
static boolean sfx_initialized = false;
static boolean use_sfx_prefix;

static void ComputeStep(channel_t *ch)
{
    uint64_t step = ((uint64_t) ch->sfx->rate << 32) / output_rate;

    // Pitch shifting with the same ratio as the SDL module (an
    // approximation of vanilla behaviour based on measurements).
    if (ch->pitch != NORM_PITCH)
    {
        int pitch = BETWEEN(1, 2 * NORM_PITCH - 1, ch->pitch);

        step = step * NORM_PITCH / (uint64_t) (2 * NORM_PITCH - pitch);
    }

    ch->step = step;
}

// Load and convert a sound effect lump. Returns NULL if the lump is
// not a valid sound.
static lr_sfx_t *CacheSFX(sfxinfo_t *sfxinfo)
{
    int lumpnum = sfxinfo->lumpnum;
    unsigned int lumplen;
    unsigned int samplerate;
    unsigned int bits;
    unsigned int length;
    unsigned int i;
    byte *lump;
    byte *data;
    lr_sfx_t *snd;

    if (lumpnum < 0)
    {
        return NULL;
    }

    lump = W_CacheLumpNum(lumpnum, PU_STATIC);
    lumplen = W_LumpLength(lumpnum);
    data = lump;

    // [crispy] Check if this is a valid RIFF wav file
    if (lumplen > 44 && memcmp(data, "RIFF", 4) == 0
     && memcmp(data + 8, "WAVEfmt ", 8) == 0)
    {
        unsigned int check;

        // Make sure this is a mono PCM format file:
        // "fmt " chunk size must be 16, format 1 (PCM), one channel.
        check = data[16] | (data[17] << 8) | (data[18] << 16)
              | ((unsigned int) data[19] << 24);
        if (check != 16
         || (data[20] | (data[21] << 8)) != 1
         || (data[22] | (data[23] << 8)) != 1)
        {
            W_ReleaseLumpNum(lumpnum);
            return NULL;
        }

        samplerate = data[24] | (data[25] << 8) | (data[26] << 16)
                   | ((unsigned int) data[27] << 24);
        length = data[40] | (data[41] << 8) | (data[42] << 16)
               | ((unsigned int) data[43] << 24);

        if (length > lumplen - 44)
        {
            length = lumplen - 44;
        }

        bits = data[34] | (data[35] << 8);

        // Reject non 8 or 16 bit
        if (bits != 16 && bits != 8)
        {
            W_ReleaseLumpNum(lumpnum);
            return NULL;
        }

        data += 44;
    }
    // Check the header, and ensure this is a valid sound
    else if (lumplen >= 8 && data[0] == 0x03 && data[1] == 0x00)
    {
        // 16 bit sample rate field, 32 bit length field
        samplerate = (data[3] << 8) | data[2];
        length = ((unsigned int) data[7] << 24) | (data[6] << 16)
               | (data[5] << 8) | data[4];

        // If the header specifies that the length of the sound is
        // greater than the length of the lump itself, this is an invalid
        // sound lump. Sounds of less than 49 samples are discarded too,
        // as this is how DMX behaves.

        if (length > lumplen - 8 || length <= 48)
        {
            W_ReleaseLumpNum(lumpnum);
            return NULL;
        }

        // All Doom sounds are 8-bit
        bits = 8;

        // The DMX sound library seems to skip the first 16 and last 16
        // bytes of the lump - reason unknown.
        data += 8 + 16;
        length -= 32;
    }
    else
    {
        // Invalid sound
        W_ReleaseLumpNum(lumpnum);
        return NULL;
    }

    if (bits == 16)
    {
        length /= 2;
    }

    if (samplerate == 0 || length == 0)
    {
        W_ReleaseLumpNum(lumpnum);
        return NULL;
    }

    snd = malloc(sizeof(lr_sfx_t));
    snd->samples = malloc(length * sizeof(int16_t));

    if (snd->samples == NULL)
    {
        free(snd);
        W_ReleaseLumpNum(lumpnum);
        return NULL;
    }

    if (bits == 8)
    {
        for (i = 0; i < length; ++i)
        {
            snd->samples[i] = (int16_t) ((data[i] - 128) * 256);
        }
    }
    else
    {
        for (i = 0; i < length; ++i)
        {
            snd->samples[i] = (int16_t) (data[2 * i] | (data[2 * i + 1] << 8));
        }
    }

    snd->sfxinfo = sfxinfo;
    snd->length = length;
    snd->rate = samplerate;
    snd->next = cached_sounds;
    cached_sounds = snd;

    sfxinfo->driver_data = snd;

    // don't need the original lump any more
    W_ReleaseLumpNum(lumpnum);

    return snd;
}

static void FreeCachedSounds(void)
{
    while (cached_sounds != NULL)
    {
        lr_sfx_t *next = cached_sounds->next;

        cached_sounds->sfxinfo->driver_data = NULL;
        free(cached_sounds->samples);
        free(cached_sounds);
        cached_sounds = next;
    }
}

static void GetSfxLumpName(sfxinfo_t *sfx, char *buf, size_t buf_len)
{
    // Linked sfx lumps? Get the lump number for the sound linked to.

    if (sfx->link != NULL)
    {
        sfx = sfx->link;
    }

    // Doom adds a DS* prefix to sound lumps; Heretic and Hexen don't
    // do this.

    if (use_sfx_prefix)
    {
        M_snprintf(buf, buf_len, "ds%s", DEH_String(sfx->name));
    }
    else
    {
        M_StringCopy(buf, DEH_String(sfx->name), buf_len);
    }
}

static void I_LR_PrecacheSounds(sfxinfo_t *sounds, int num_sounds)
{
    char namebuf[9];
    int i;

    for (i = 0; i < num_sounds; ++i)
    {
        GetSfxLumpName(&sounds[i], namebuf, sizeof(namebuf));

        sounds[i].lumpnum = W_CheckNumForName(namebuf);

        if (sounds[i].lumpnum != -1 && sounds[i].driver_data == NULL)
        {
            CacheSFX(&sounds[i]);
        }
    }
}

static int I_LR_GetSfxLumpNum(sfxinfo_t *sfx)
{
    char namebuf[9];

    GetSfxLumpName(sfx, namebuf, sizeof(namebuf));

    // [crispy] make missing sounds non-fatal
    return W_CheckNumForName(namebuf);
}

static void I_LR_UpdateSoundParams(int handle, int vol, int sep)
{
    channel_t *ch;
    int left, right;

    if (!sfx_initialized || handle < 0 || handle >= NUM_CHANNELS)
    {
        return;
    }

    ch = &channels[handle];

    left = ((254 - sep) * vol) / 127;
    right = ((sep) * vol) / 127;

    ch->left = BETWEEN(0, 255, left);
    ch->right = BETWEEN(0, 255, right);
}

static int I_LR_StartSound(sfxinfo_t *sfxinfo, int channel, int vol, int sep,
                           int pitch)
{
    channel_t *ch;
    lr_sfx_t *snd;

    if (!sfx_initialized || channel < 0 || channel >= NUM_CHANNELS)
    {
        return -1;
    }

    ch = &channels[channel];

    // Release a sound effect if there is already one playing
    // on this channel
    ch->sfx = NULL;

    snd = sfxinfo->driver_data;

    if (snd == NULL)
    {
        snd = CacheSFX(sfxinfo);

        if (snd == NULL)
        {
            return -1;
        }
    }

    ch->sfx = snd;
    ch->pos = 0;
    ch->pitch = snd_pitchshift ? pitch : NORM_PITCH;
    ComputeStep(ch);

    I_LR_UpdateSoundParams(channel, vol, sep);

    return channel;
}

static void I_LR_StopSound(int handle)
{
    if (!sfx_initialized || handle < 0 || handle >= NUM_CHANNELS)
    {
        return;
    }

    channels[handle].sfx = NULL;
}

static boolean I_LR_SoundIsPlaying(int handle)
{
    if (!sfx_initialized || handle < 0 || handle >= NUM_CHANNELS)
    {
        return false;
    }

    return channels[handle].sfx != NULL;
}

static void I_LR_UpdateSound(void)
{
    // Channels are released by the mixer when their sound ends.
}

static void I_LR_ShutdownSound(void)
{
    if (!sfx_initialized)
    {
        return;
    }

    memset(channels, 0, sizeof(channels));
    FreeCachedSounds();
    sfx_initialized = false;
}

static boolean I_LR_InitSound(GameMission_t mission)
{
    use_sfx_prefix = (mission == doom || mission == strife);

    memset(channels, 0, sizeof(channels));
    sfx_initialized = true;

    return true;
}

static void MixChannel(channel_t *ch, int32_t *mix, unsigned int frames)
{
    const lr_sfx_t *snd = ch->sfx;
    const int16_t *samples = snd->samples;
    const uint64_t end = (uint64_t) snd->length << 32;
    const uint64_t step = ch->step;
    const int32_t left = ch->left;
    const int32_t right = ch->right;
    uint64_t pos = ch->pos;
    unsigned int i;

    for (i = 0; i < frames && pos < end; ++i)
    {
        uint32_t idx = (uint32_t) (pos >> 32);
        int32_t frac = (int32_t) ((pos >> 17) & 0x7fff);
        int32_t a = samples[idx];
        int32_t b = idx + 1 < snd->length ? samples[idx + 1] : a;
        int32_t s = a + (int32_t) (((int64_t) (b - a) * frac) >> 15);

        mix[2 * i]     += (s * left) / 255;
        mix[2 * i + 1] += (s * right) / 255;

        pos += step;
    }

    ch->pos = pos;

    if (pos >= end)
    {
        ch->sfx = NULL;
    }
}

static void MixSoundEffects(int32_t *mix, unsigned int frames)
{
    int i;

    if (!sfx_initialized)
    {
        return;
    }

    for (i = 0; i < NUM_CHANNELS; ++i)
    {
        if (channels[i].sfx != NULL)
        {
            MixChannel(&channels[i], mix, frames);
        }
    }
}

static const snddevice_t sound_libretro_devices[] =
{
    SNDDEVICE_SB,
    SNDDEVICE_PAS,
    SNDDEVICE_GUS,
    SNDDEVICE_WAVEBLASTER,
    SNDDEVICE_SOUNDCANVAS,
    SNDDEVICE_AWE32,
};

const sound_module_t sound_libretro_module =
{
    sound_libretro_devices,
    arrlen(sound_libretro_devices),
    I_LR_InitSound,
    I_LR_ShutdownSound,
    I_LR_GetSfxLumpNum,
    I_LR_UpdateSound,
    I_LR_UpdateSoundParams,
    I_LR_StartSound,
    I_LR_StopSound,
    I_LR_SoundIsPlaying,
    I_LR_PrecacheSounds,
};

// ---------------------------------------------------------------------
// PC speaker (driver for the pcsound/ library)
// ---------------------------------------------------------------------

#define SQUARE_WAVE_AMP 0x2000

static pcsound_callback_func pcs_callback = NULL;

// current_remaining is the number of remaining samples that must be
// played before we invoke the callback to get the next frequency.
static int pcs_remaining;
static int pcs_freq;
static int pcs_phase;

static int PCSound_LR_Init(pcsound_callback_func callback_func)
{
    pcs_callback = callback_func;
    pcs_freq = 0;
    pcs_remaining = 0;
    pcs_phase = 0;

    return 1;
}

static void PCSound_LR_Shutdown(void)
{
    pcs_callback = NULL;
}

pcsound_driver_t pcsound_libretro_driver =
{
    "libretro",
    PCSound_LR_Init,
    PCSound_LR_Shutdown,
};

static void MixPCSpeaker(int32_t *mix, unsigned int frames)
{
    unsigned int i;

    if (pcs_callback == NULL)
    {
        return;
    }

    for (i = 0; i < frames; ++i)
    {
        int value;

        // Has this sound expired? If so, invoke the callback to get
        // the next frequency.

        while (pcs_remaining == 0)
        {
            int frequency;

            pcs_callback(&pcs_remaining, &frequency);

            if (pcs_freq != frequency)
            {
                pcs_freq = frequency;
                pcs_phase = 0;
            }

            pcs_remaining = (pcs_remaining * (int) output_rate) / 1000;

            if (pcs_remaining <= 0)
            {
                pcs_remaining = 1;
            }
        }

        if (pcs_freq == 0)
        {
            value = 0;
        }
        else
        {
            // Determine whether we are at a peak or trough in the current
            // sound. Multiply by 2 so that frac % 2 will give 0 or 1
            // depending on whether we are at a peak or trough.
            int64_t frac = ((int64_t) pcs_phase * pcs_freq * 2) / output_rate;

            value = (frac % 2) == 0 ? SQUARE_WAVE_AMP : -SQUARE_WAVE_AMP;
            ++pcs_phase;
        }

        --pcs_remaining;

        mix[2 * i] += value;
        mix[2 * i + 1] += value;
    }
}

// ---------------------------------------------------------------------
// Music modules that are not available in the libretro build.
// ---------------------------------------------------------------------

void I_InitTimidityConfig(void)
{
}

static boolean MusicPack_Init(void)
{
    return false;
}

static void MusicPack_Shutdown(void)
{
}

static void MusicPack_SetMusicVolume(int volume)
{
    (void) volume;
}

static void MusicPack_PauseMusic(void)
{
}

static void MusicPack_ResumeMusic(void)
{
}

static void *MusicPack_RegisterSong(void *data, int len)
{
    (void) data;
    (void) len;
    return NULL;
}

static void MusicPack_UnRegisterSong(void *handle)
{
    (void) handle;
}

static void MusicPack_PlaySong(void *handle, boolean looping)
{
    (void) handle;
    (void) looping;
}

static void MusicPack_StopSong(void)
{
}

static boolean MusicPack_MusicIsPlaying(void)
{
    return false;
}

const music_module_t music_pack_module =
{
    NULL,
    0,
    MusicPack_Init,
    MusicPack_Shutdown,
    MusicPack_SetMusicVolume,
    MusicPack_PauseMusic,
    MusicPack_ResumeMusic,
    MusicPack_RegisterSong,
    MusicPack_UnRegisterSong,
    MusicPack_PlaySong,
    MusicPack_StopSong,
    MusicPack_MusicIsPlaying,
    NULL,
};

// ---------------------------------------------------------------------
// Output
// ---------------------------------------------------------------------

#define MIX_CHUNK 1024

void LR_SoundSetSampleRate(unsigned rate)
{
    int i;

    if (rate == 0 || rate == output_rate)
    {
        return;
    }

    output_rate = rate;

    for (i = 0; i < NUM_CHANNELS; ++i)
    {
        if (channels[i].sfx != NULL)
        {
            ComputeStep(&channels[i]);
        }
    }

    LR_OPLSetSampleRate(rate);
}

void LR_SoundRender(int16_t *buffer, unsigned frames)
{
    static int32_t mix[2 * MIX_CHUNK];

    while (frames > 0)
    {
        unsigned int n = frames < MIX_CHUNK ? frames : MIX_CHUNK;
        unsigned int i;

        memset(mix, 0, sizeof(int32_t) * 2 * n);

        MixSoundEffects(mix, n);
        MixPCSpeaker(mix, n);
        LR_OPLMix(mix, n);

        for (i = 0; i < 2 * n; ++i)
        {
            buffer[i] = (int16_t) BETWEEN(-32768, 32767, mix[i]);
        }

        buffer += 2 * n;
        frames -= n;
    }
}
