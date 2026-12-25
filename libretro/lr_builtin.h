//
// AYCDoom: the WAD files built into the core (lr_builtin.c), the graphics
// that the core adds to a game (DOOM: the tiny key icons of the split
// screen's small views). A game loads its own after the IWAD, before any
// other WAD file, which can replace its lumps.
//

#ifndef LR_BUILTIN_H
#define LR_BUILTIN_H

#include "w_file.h"

// The name to give W_AddFile() for DOOM's built-in WAD.
#define LR_BUILTIN_DOOM_WAD "<aycdoom>/aycdoom_doom.wad"

// Called by W_OpenFile(): the built-in WAD of this name, or NULL for any
// other path.
wad_file_t *LR_OpenBuiltinWad(const char *path);

#endif
