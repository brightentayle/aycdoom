//
// AYCDoom: the WAD files built into the core, read from memory. See
// lr_builtin.h; libretro/data/ has the files themselves, and
// libretro/data/wad2c.py turns them into lr_builtin_wads.h.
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

#include "m_misc.h"
#include "z_zone.h"

#include "lr_builtin.h"
#include "lr_builtin_wads.h"

static const struct
{
    const char *path;
    const unsigned char *data;
    unsigned int length;
} builtin_wads[] =
{
    { LR_BUILTIN_DOOM_WAD, lr_builtin_doom_wad, sizeof(lr_builtin_doom_wad) },
};

static void Builtin_CloseFile(wad_file_t *wad);
static size_t Builtin_Read(wad_file_t *wad, unsigned int offset,
                           void *buffer, size_t buffer_len);

static wad_file_class_t builtin_wad_file =
{
    NULL,
    Builtin_CloseFile,
    Builtin_Read,
};

wad_file_t *LR_OpenBuiltinWad(const char *path)
{
    size_t i;

    for (i = 0; i < arrlen(builtin_wads); i++)
    {
        if (!strcmp(path, builtin_wads[i].path))
        {
            wad_file_t *const wad = Z_Malloc(sizeof(*wad), PU_STATIC, 0);

            // a copy of its own, that the game may change as it would a
            // file's lumps read into memory
            wad->file_class = &builtin_wad_file;
            wad->length = builtin_wads[i].length;
            wad->mapped = Z_Malloc(wad->length, PU_STATIC, 0);
            memcpy(wad->mapped, builtin_wads[i].data, wad->length);
            wad->path = M_StringDuplicate(path);

            return wad;
        }
    }

    return NULL;
}

static void Builtin_CloseFile(wad_file_t *wad)
{
    Z_Free(wad->mapped);
    free(wad->path);
    Z_Free(wad);
}

static size_t Builtin_Read(wad_file_t *wad, unsigned int offset,
                           void *buffer, size_t buffer_len)
{
    if (offset >= wad->length)
    {
        return 0;
    }

    if (buffer_len > wad->length - offset)
    {
        buffer_len = wad->length - offset;
    }
    memcpy(buffer, wad->mapped + offset, buffer_len);

    return buffer_len;
}
