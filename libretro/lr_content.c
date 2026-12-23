//
// AYCDoom - libretro port of Crispy Doom
//
// Content handling: an IWAD runs on its own; a PWAD needs a compatible
// IWAD, which is looked up in the PWAD's own folder and the folders
// above it (parent, then grandparent), then in <system>/aycdoom.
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

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dirent.h>
#endif

#include "doomtype.h"
#include "i_system.h"
#include "m_misc.h"

#include "lr_private.h"

// How many folder levels to search for an IWAD: the PWAD's own folder,
// its parent and its grandparent.
#define SEARCH_LEVELS 3

// Sanity limit for WAD directories that we read.
#define MAX_LUMPS 65536

typedef struct
{
    boolean valid;
    boolean iwad;

    // Maps found in the WAD.
    boolean has_mapxx;      // MAP01-MAP99
    int max_episode;        // highest x in ExMy (0 if none)

    // Lumps that identify the IWAD.
    boolean has_map01;
    boolean has_e1m1;
    boolean has_e2m1;
    boolean has_e4m1;
    boolean has_freedoom;
    boolean has_freedm;

    // Lumps that only one game has: a sprite of each game's IWAD (as
    // Chocolate Doom tells them apart), the scripts of Hexen's maps,
    // the dialogues of Strife's.
    boolean has_heretic_sprite;  // IMPXA1
    boolean has_hexen_sprite;    // ETTNA1
    boolean has_strife_sprite;   // AGRDA1
    boolean has_behavior;        // BEHAVIOR
    boolean has_script;          // SCRIPTxx

    // ExMy maps (the PWADs of Doom and of Heretic): things that only the
    // monsters of one of the two games use.
    int doom_things;
    int heretic_things;
} wadinfo_t;

static uint32_t ReadLE32(const byte *p)
{
    return (uint32_t) p[0] | ((uint32_t) p[1] << 8)
         | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
}

static boolean LumpIs(const char *name, const char *wanted)
{
    return strncasecmp(name, wanted, 8) == 0;
}

static void CheckLump(wadinfo_t *info, const char name[8])
{
    char buf[9];
    int i;

    for (i = 0; i < 8 && name[i] != '\0'; ++i)
    {
        buf[i] = (char) toupper((unsigned char) name[i]);
    }
    buf[i] = '\0';

    // MAPxx
    if (i == 5 && !strncmp(buf, "MAP", 3)
     && isdigit((unsigned char) buf[3]) && isdigit((unsigned char) buf[4]))
    {
        info->has_mapxx = true;
    }

    // ExMy (ExMyy for E1M10 and the like)
    if ((i == 4 || i == 5) && buf[0] == 'E' && buf[2] == 'M'
     && isdigit((unsigned char) buf[1]) && isdigit((unsigned char) buf[3])
     && (i == 4 || isdigit((unsigned char) buf[4])))
    {
        int episode = buf[1] - '0';

        if (episode > info->max_episode)
        {
            info->max_episode = episode;
        }
    }

    if (LumpIs(buf, "MAP01"))    info->has_map01 = true;
    if (LumpIs(buf, "E1M1"))     info->has_e1m1 = true;
    if (LumpIs(buf, "E2M1"))     info->has_e2m1 = true;
    if (LumpIs(buf, "E4M1"))     info->has_e4m1 = true;
    if (LumpIs(buf, "FREEDOOM")) info->has_freedoom = true;
    if (LumpIs(buf, "FREEDM"))   info->has_freedm = true;

    if (LumpIs(buf, "IMPXA1"))   info->has_heretic_sprite = true;
    if (LumpIs(buf, "ETTNA1"))   info->has_hexen_sprite = true;
    if (LumpIs(buf, "AGRDA1"))   info->has_strife_sprite = true;
    if (LumpIs(buf, "BEHAVIOR")) info->has_behavior = true;

    if (i == 8 && !strncmp(buf, "SCRIPT", 6)
     && isdigit((unsigned char) buf[6]) && isdigit((unsigned char) buf[7]))
    {
        info->has_script = true;
    }
}

// Doom's monsters of ExMy maps, Heretic's of the same numbers' range that
// Doom's ExMy maps never use (Heretic's other monsters have the numbers
// of Doom's keys and the like).
static void CheckThing(wadinfo_t *info, int type)
{
    switch (type)
    {
        case 3001: case 3002: case 3003: case 3004: case 3005: case 3006:
        case 58:
            info->doom_things++;
            break;

        case 45: case 46: case 64: case 65: case 66: case 68: case 69:
        case 70: case 90: case 92:
            info->heretic_things++;
            break;

        default:
            break;
    }
}

// The things of the THINGS lump of a PWAD's ExMy map (10 bytes each in
// the Doom format, the type at byte 6).
static void CheckThings(FILE *f, wadinfo_t *info, uint32_t pos,
                        uint32_t size)
{
    byte *things;
    uint32_t i;

    if (size == 0 || size > 1024 * 1024 || fseek(f, (long) pos, SEEK_SET) != 0)
    {
        return;
    }

    things = malloc(size);

    if (things != NULL && fread(things, 1, size, f) == size)
    {
        for (i = 0; i + 10 <= size; i += 10)
        {
            CheckThing(info, things[i + 6] | (things[i + 7] << 8));
        }
    }

    free(things);
}

// Which game a WAD is for: the IWAD's own sprites, else what its maps
// need (a PWAD).
static lr_game_id_t WadGame(const wadinfo_t *info)
{
    if (info->has_hexen_sprite || info->has_behavior)
    {
        return LR_GAME_HEXEN;
    }

    if (info->has_strife_sprite || info->has_script)
    {
        return LR_GAME_STRIFE;
    }

    if (info->has_heretic_sprite
     || (info->max_episode > 0 && !info->has_mapxx
         && info->heretic_things > info->doom_things))
    {
        return LR_GAME_HERETIC;
    }

    return LR_GAME_DOOM;
}

static boolean ReadWadInfo(const char *path, wadinfo_t *info)
{
    FILE *f;
    byte header[12];
    uint32_t numlumps, infotableofs, i;
    byte *dir;

    memset(info, 0, sizeof(*info));

    f = M_fopen(path, "rb");

    if (f == NULL)
    {
        return false;
    }

    if (fread(header, 1, sizeof(header), f) != sizeof(header)
     || (memcmp(header, "IWAD", 4) != 0 && memcmp(header, "PWAD", 4) != 0))
    {
        fclose(f);
        return false;
    }

    info->iwad = memcmp(header, "IWAD", 4) == 0;
    numlumps = ReadLE32(header + 4);
    infotableofs = ReadLE32(header + 8);

    if (numlumps > MAX_LUMPS || fseek(f, (long) infotableofs, SEEK_SET) != 0)
    {
        fclose(f);
        return false;
    }

    dir = malloc(numlumps * 16 + 1);

    if (dir == NULL || fread(dir, 16, numlumps, f) != numlumps)
    {
        free(dir);
        fclose(f);
        return false;
    }

    for (i = 0; i < numlumps; ++i)
    {
        CheckLump(info, (const char *) dir + i * 16 + 8);
    }

    // A PWAD's ExMy maps: Doom's or Heretic's?
    if (!info->iwad && info->max_episode > 0)
    {
        for (i = 1; i < numlumps; ++i)
        {
            const byte *entry = dir + i * 16;
            const char *prev = (const char *) entry - 16 + 8;

            if (!strncasecmp((const char *) entry + 8, "THINGS", 8)
             && toupper((unsigned char) prev[0]) == 'E'
             && toupper((unsigned char) prev[2]) == 'M')
            {
                CheckThings(f, info, ReadLE32(entry), ReadLE32(entry + 4));
            }
        }
    }

    fclose(f);
    free(dir);

    info->valid = true;
    return true;
}

static boolean HasExtension(const char *name, const char *ext)
{
    size_t len = strlen(name);
    size_t ext_len = strlen(ext);

    return len > ext_len && !strcasecmp(name + len - ext_len, ext);
}

static boolean NameStartsWith(const char *name, const char *prefix)
{
    return !strncasecmp(name, prefix, strlen(prefix));
}

static boolean NameContains(const char *name, const char *part)
{
    size_t part_len = strlen(part);

    for (; *name != '\0'; ++name)
    {
        if (!strncasecmp(name, part, part_len))
        {
            return true;
        }
    }

    return false;
}

// Rates how well an IWAD of Heretic, Hexen or Strife suits the PWAD of
// the same game.
static int ScoreOtherIWAD(lr_game_id_t game, const wadinfo_t *iwad,
                          const wadinfo_t *pwad)
{
    switch (game)
    {
        case LR_GAME_HERETIC:
            // Episodes 4 and 5 are in Heretic: Shadow of the Serpent
            // Riders only; the shareware IWAD has episode 1 only.
            if (pwad->max_episode >= 4 && !iwad->has_e4m1) return 0;
            if (pwad->max_episode >= 2 && !iwad->has_e2m1) return 0;
            if (iwad->has_e4m1)                            return 100;
            return iwad->has_e2m1 ? 90 : 10;

        case LR_GAME_HEXEN:
        case LR_GAME_STRIFE:
        default:
            return 100;
    }
}

// Rates how well an IWAD suits the PWAD. Returns 0 if it cannot be used.
static int ScoreIWAD(const char *name, const wadinfo_t *iwad,
                     const wadinfo_t *pwad)
{
    boolean commercial = iwad->has_map01;
    boolean doom1 = iwad->has_e1m1 && !iwad->has_map01;
    boolean shareware = doom1 && !iwad->has_e2m1 && !iwad->has_freedoom;
    boolean final_doom = NameContains(name, "plutonia")
                      || NameContains(name, "tnt");
    lr_game_id_t game = WadGame(iwad);

    // An IWAD of another game.
    if (game != WadGame(pwad))
    {
        return 0;
    }

    if (game != LR_GAME_DOOM)
    {
        return ScoreOtherIWAD(game, iwad, pwad);
    }

    // Not a Doom IWAD, or a total conversion that PWADs are not made for.
    if ((!commercial && !doom1)
     || NameStartsWith(name, "chex")
     || NameStartsWith(name, "hacx") || NameStartsWith(name, "rekkr"))
    {
        return 0;
    }

    // The shareware IWAD refuses PWADs.
    if (shareware)
    {
        return 0;
    }

    if (pwad->has_mapxx)
    {
        // Doom II maps.
        if (!commercial)          return 0;
        if (iwad->has_freedm)     return 10;
        if (iwad->has_freedoom)   return 70;
        if (final_doom)           return 50;
        if (NameStartsWith(name, "doom2")) return 100;
        return 90;  // a Doom II IWAD under another name
    }

    if (pwad->max_episode > 0)
    {
        // Doom maps; episode 4 needs The Ultimate Doom. (Episodes 5 and 6
        // are Sigil, which Crispy Doom adds to The Ultimate Doom.)
        if (!doom1)                                      return 0;
        if (pwad->max_episode >= 4 && !iwad->has_e4m1)   return 0;
        if (pwad->max_episode >= 2 && !iwad->has_e2m1)   return 0;
        if (iwad->has_freedoom)                          return 70;
        if (iwad->has_e4m1)                              return 100;
        return 90;
    }

    // No maps (graphics, sounds, music or DEHACKED only): any IWAD will
    // do, prefer the commercial games.
    if (commercial)
    {
        if (iwad->has_freedm)     return 10;
        if (iwad->has_freedoom)   return 70;
        if (final_doom)           return 50;
        return NameStartsWith(name, "doom2") ? 100 : 90;
    }

    if (iwad->has_freedoom)       return 65;
    return iwad->has_e4m1 ? 95 : 85;
}

typedef struct
{
    char *path;
    int score;
} candidate_t;

static void ConsiderFile(const char *dir, const char *name,
                         const char *pwad_path, const wadinfo_t *pwad,
                         candidate_t *best)
{
    wadinfo_t info;
    char *path;
    int score;

    if (!HasExtension(name, ".wad") && !HasExtension(name, ".iwad"))
    {
        return;
    }

    path = M_StringJoin(dir, DIR_SEPARATOR_S, name, NULL);

    if (!strcmp(path, pwad_path) || !ReadWadInfo(path, &info) || !info.iwad)
    {
        free(path);
        return;
    }

    score = ScoreIWAD(name, &info, pwad);

    LR_Log(RETRO_LOG_DEBUG, "IWAD candidate %s: score %d\n", path, score);

    // Strictly better only: earlier folders (closer to the PWAD) and
    // earlier names win ties.
    if (score > best->score)
    {
        free(best->path);
        best->path = path;
        best->score = score;
    }
    else
    {
        free(path);
    }
}

// Lists the names of the files in a folder, sorted (so that choices do
// not depend on the order of the directory listing).
static char **ListFolder(const char *dir, size_t *count)
{
    char **names = NULL;
    size_t num_names = 0;
    size_t i, j;

#ifdef _WIN32
    // Paths are UTF-8, as everywhere else in the game.
    WIN32_FIND_DATAW data;
    HANDLE handle = INVALID_HANDLE_VALUE;
    char *pattern = M_StringJoin(dir, "\\*", NULL);
    wchar_t *wpattern = M_ConvertUtf8ToWide(pattern);

    if (wpattern != NULL)
    {
        handle = FindFirstFileW(wpattern, &data);
        free(wpattern);
    }

    free(pattern);

    if (handle != INVALID_HANDLE_VALUE)
    {
        do
        {
            char *name;

            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                continue;
            }

            name = M_ConvertWideToUtf8(data.cFileName);

            if (name != NULL)
            {
                names = I_Realloc(names, (num_names + 1) * sizeof(char *));
                names[num_names++] = name;
            }
        } while (FindNextFileW(handle, &data));

        FindClose(handle);
    }
#else
    DIR *d = opendir(dir);
    struct dirent *entry;

    if (d != NULL)
    {
        while ((entry = readdir(d)) != NULL)
        {
            if (entry->d_name[0] == '.')
            {
                continue;
            }

            names = I_Realloc(names, (num_names + 1) * sizeof(char *));
            names[num_names++] = M_StringDuplicate(entry->d_name);
        }

        closedir(d);
    }
#endif

    for (i = 1; i < num_names; ++i)
    {
        for (j = i; j > 0 && strcasecmp(names[j - 1], names[j]) > 0; --j)
        {
            char *tmp = names[j];
            names[j] = names[j - 1];
            names[j - 1] = tmp;
        }
    }

    *count = num_names;
    return names;
}

static void FreeList(char **names, size_t count)
{
    size_t i;

    for (i = 0; i < count; ++i)
    {
        free(names[i]);
    }

    free(names);
}

// Scans one folder for IWADs, keeping the best candidate.
static void ScanFolder(const char *dir, const char *pwad_path,
                       const wadinfo_t *pwad, candidate_t *best)
{
    candidate_t folder_best = { NULL, 0 };
    size_t num_names;
    char **names = ListFolder(dir, &num_names);
    size_t i;

    for (i = 0; i < num_names; ++i)
    {
        ConsiderFile(dir, names[i], pwad_path, pwad, &folder_best);
    }

    FreeList(names, num_names);

    if (folder_best.score > best->score)
    {
        free(best->path);
        *best = folder_best;
    }
    else
    {
        free(folder_best.path);
    }
}

// Looks for "<wad base name>.deh" or ".bex" next to the WAD (any
// letter case), also ".hhe" for Heretic. Hexen has no DEHACKED.
static char *FindDehackedPatch(const char *wad_path, lr_game_id_t game)
{
    const char *wad_name = M_BaseName(wad_path);
    const char *dot = strrchr(wad_name, '.');
    size_t base_len = dot != NULL ? (size_t) (dot - wad_name)
                                  : strlen(wad_name);
    char *dir = M_DirName(wad_path);
    char *result = NULL;
    size_t num_names;
    char **names = ListFolder(dir, &num_names);
    size_t i;

    for (i = 0; i < num_names && result == NULL && game != LR_GAME_HEXEN;
         ++i)
    {
        const char *name = names[i];

        if (strlen(name) == base_len + 4
         && !strncasecmp(name, wad_name, base_len)
         && (!strcasecmp(name + base_len, ".deh")
          || !strcasecmp(name + base_len, ".bex")
          || (game == LR_GAME_HERETIC
              && !strcasecmp(name + base_len, ".hhe"))))
        {
            result = M_StringJoin(dir, DIR_SEPARATOR_S, name, NULL);
        }
    }

    FreeList(names, num_names);
    free(dir);

    return result;
}

static const char *PackForIWAD(const char *iwad_path)
{
    static const char *const known[] =
    {
        "doom2.wad", "plutonia.wad", "tnt.wad", "doom.wad", "doom1.wad",
        "doom2f.wad", "freedoom2.wad", "freedoom1.wad", "freedm.wad",
    };
    const char *name = M_BaseName(iwad_path);
    size_t i;

    for (i = 0; i < arrlen(known); ++i)
    {
        if (!strcasecmp(name, known[i]))
        {
            return NULL;
        }
    }

    // Crispy Doom identifies Final Doom by file name. Help it out when
    // the file was renamed.
    if (NameContains(name, "plutonia"))
    {
        return "plutonia";
    }

    if (NameContains(name, "tnt"))
    {
        return "tnt";
    }

    return NULL;
}

boolean LR_ResolveContent(const char *path, const char *search_dir,
                          const char *system_dir,
                          lr_content_t *content,
                          char *error, size_t error_len)
{
    wadinfo_t info;
    candidate_t best = { NULL, 0 };
    char *dir;
    int level;

    memset(content, 0, sizeof(*content));

    if (!ReadWadInfo(path, &info))
    {
        M_snprintf(error, error_len, "%s is not a valid WAD file.",
                   M_BaseName(path));
        return false;
    }

    if (info.iwad)
    {
        content->game = WadGame(&info);
        content->iwad = M_StringDuplicate(path);
        content->pack = content->game == LR_GAME_DOOM ? PackForIWAD(path)
                                                      : NULL;
        content->deh = FindDehackedPatch(path, content->game);
        return true;
    }

    // A PWAD: find an IWAD for it.
    dir = search_dir != NULL ? M_StringDuplicate(search_dir)
                             : M_DirName(path);

    for (level = 0; level < SEARCH_LEVELS && dir != NULL; ++level)
    {
        char *parent;

        ScanFolder(dir[0] != '\0' ? dir : DIR_SEPARATOR_S, path, &info, &best);

        if (dir[0] == '\0')
        {
            // Scanned the root folder.
            break;
        }

        parent = M_DirName(dir);

        if (!strcmp(parent, dir))
        {
            free(parent);
            break;
        }

        free(dir);
        dir = parent;
    }

    free(dir);

    // The IWADs of the system folder: used when the folders of the PWAD
    // have none as good.
    if (system_dir != NULL && system_dir[0] != '\0')
    {
        ScanFolder(system_dir, path, &info, &best);
    }

    if (best.path == NULL)
    {
        static const char *const needed[] =
        {
            NULL,                                // Doom: below
            "heretic.wad",
            "hexen.wad",
            "strife1.wad",
        };
        const lr_game_id_t game = WadGame(&info);

        M_snprintf(error, error_len,
                   "No compatible IWAD found for %s. Put the IWAD it needs "
                   "(%s) in the same folder, in the folder above it or in "
                   "<system>/aycdoom.",
                   M_BaseName(path),
                   game != LR_GAME_DOOM ? needed[game] :
                   info.has_mapxx ? "e.g. doom2.wad or freedoom2.wad" :
                   info.max_episode > 0 ? "e.g. doom.wad or freedoom1.wad" :
                                          "e.g. doom2.wad or doom.wad");
        return false;
    }

    content->game = WadGame(&info);
    content->iwad = best.path;
    content->pack = content->game == LR_GAME_DOOM ? PackForIWAD(best.path)
                                                  : NULL;
    content->pwad = M_StringDuplicate(path);
    content->deh = FindDehackedPatch(path, content->game);

    return true;
}

void LR_FreeContent(lr_content_t *content)
{
    free(content->iwad);
    free(content->pwad);
    free(content->deh);
    memset(content, 0, sizeof(*content));
}
