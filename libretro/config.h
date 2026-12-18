//
// AYCDoom - libretro port of Crispy Doom
//
// Static configuration header used by Makefile.libretro instead of the
// header that autotools/CMake would generate for the SDL build.
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//

#ifndef AYCDOOM_CONFIG_H
#define AYCDOOM_CONFIG_H

// Crispy Doom identity. Kept unchanged so that config files are named
// "default.cfg" and "crispy-doom.cfg", exactly like the SDL build.
#define PACKAGE_NAME "Crispy Doom"
#define PACKAGE_TARNAME "crispy-doom"
#define PACKAGE_VERSION "7.2.0"
#define PACKAGE_STRING "Crispy Doom 7.2.0"
#define PROGRAM_PREFIX "crispy-"

// Version of the libretro port itself.
#define AYCDOOM_VERSION "0.1.0"

// The libretro build has no SDL, SDL_mixer or SDL_net dependency.
#define DISABLE_SDL2MIXER 1
#define DISABLE_SDL2NET 1

#define HAVE_DECL_STRCASECMP 1
#define HAVE_DECL_STRNCASECMP 1
#define HAVE_QSORT 1

#if !defined(_MSC_VER)
#define HAVE_DIRENT_H 1
#endif

#endif
