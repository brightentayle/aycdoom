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
//	Endianess handling, swapping 16bit and 32bit.
//


#ifndef __I_SWAP__
#define __I_SWAP__

#ifdef __LIBRETRO__

// [AYCDoom] The libretro build has no SDL. Provide the handful of SDL
// byte-swapping macros used by the shared sources (midifile.c,
// aes_prng.c) with plain C equivalents.

#include <stdint.h>

static inline uint16_t I_Swap16(uint16_t x)
{
    return (uint16_t) ((x << 8) | (x >> 8));
}

static inline uint32_t I_Swap32(uint32_t x)
{
    return (x << 24) | ((x << 8) & 0x00ff0000u)
         | ((x >> 8) & 0x0000ff00u) | (x >> 24);
}

#if defined(MSB_FIRST) || (defined(__BYTE_ORDER__) \
    && defined(__ORDER_BIG_ENDIAN__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
#define SYS_BIG_ENDIAN
#define SDL_SwapLE16(x) I_Swap16((uint16_t) (x))
#define SDL_SwapLE32(x) I_Swap32((uint32_t) (x))
#define SDL_SwapBE16(x) ((uint16_t) (x))
#define SDL_SwapBE32(x) ((uint32_t) (x))
#else
#define SDL_SwapLE16(x) ((uint16_t) (x))
#define SDL_SwapLE32(x) ((uint32_t) (x))
#define SDL_SwapBE16(x) I_Swap16((uint16_t) (x))
#define SDL_SwapBE32(x) I_Swap32((uint32_t) (x))
#endif

#define SHORT(x)  ((signed short) SDL_SwapLE16(x))
#define LONG(x)   ((signed int) SDL_SwapLE32(x))

#else // __LIBRETRO__

#include "SDL_endian.h"

// Endianess handling.
// WAD files are stored little endian.

// Just use SDL's endianness swapping functions.

// These are deliberately cast to signed values; this is the behaviour
// of the macros in the original source and some code relies on it.

#define SHORT(x)  ((signed short) SDL_SwapLE16(x))
#define LONG(x)   ((signed int) SDL_SwapLE32(x))

// Defines for checking the endianness of the system.

#if SDL_BYTEORDER == SDL_BIG_ENDIAN
#define SYS_BIG_ENDIAN
#endif

#endif // __LIBRETRO__

#endif

