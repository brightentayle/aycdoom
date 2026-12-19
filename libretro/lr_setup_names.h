//
// AYCDoom - libretro port of Crispy Doom
//
// Included first by every setup and textscreen source file of the core
// (see SETUP_SOURCES_C in Makefile.libretro).
//
// crispy-doom-setup is a separate program upstream, and it defines some
// global names that the game defines too (mostly its own copies of
// configuration variables, which it reads and writes through the
// configuration file like the game does). In the core both are linked
// together, so the setup ones are renamed here.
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

#ifndef LR_SETUP_NAMES_H
#define LR_SETUP_NAMES_H

#define MainMenu                 setup_MainMenu
#define gamemission              setup_gamemission

#define a11y_extra_lighting      setup_a11y_extra_lighting
#define a11y_invul_colormap      setup_a11y_invul_colormap
#define a11y_palette_changes     setup_a11y_palette_changes
#define a11y_sector_lighting     setup_a11y_sector_lighting
#define a11y_weapon_flash        setup_a11y_weapon_flash
#define a11y_weapon_palette      setup_a11y_weapon_palette
#define a11y_weapon_pspr         setup_a11y_weapon_pspr

#define graphical_startup        setup_graphical_startup
#define png_screenshots          setup_png_screenshots
#define show_diskicon            setup_show_diskicon
#define show_endoom              setup_show_endoom

#define libsamplerate_scale      setup_libsamplerate_scale
#define music_pack_path          setup_music_pack_path
#define opl_io_port              setup_opl_io_port
#define snd_cachesize            setup_snd_cachesize
#define snd_dmxoption            setup_snd_dmxoption
#define snd_maxslicetime_ms      setup_snd_maxslicetime_ms
#define snd_musiccmd             setup_snd_musiccmd
#define snd_musicdevice          setup_snd_musicdevice
#define snd_pitchshift           setup_snd_pitchshift
#define snd_samplerate           setup_snd_samplerate
#define snd_sfxdevice            setup_snd_sfxdevice
#define timidity_cfg_path        setup_timidity_cfg_path
#define use_libsamplerate        setup_use_libsamplerate
#define winmm_complevel          setup_winmm_complevel
#define winmm_midi_device        setup_winmm_midi_device
#define winmm_reset_delay        setup_winmm_reset_delay
#define winmm_reset_type         setup_winmm_reset_type

#define novert                   setup_novert
#define runcentering             setup_runcentering
#define vanilla_keyboard_mapping setup_vanilla_keyboard_mapping

#define vanilla_demo_limit       setup_vanilla_demo_limit
#define vanilla_savegame_limit   setup_vanilla_savegame_limit

#endif
