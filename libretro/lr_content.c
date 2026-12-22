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
    boolean has_other_game; // lumps of Heretic, Hexen or Strife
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

    // Heretic (ADVISOR), Hexen (MAPINFO with the Hexen startup screen),
    // Strife (ENDSTRF).
    if (LumpIs(buf, "ADVISOR") || LumpIs(buf, "STARTUP")
     || LumpIs(buf, "ENDSTRF"))
    {
        info->has_other_game = true;
    }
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

    fclose(f);

    for (i = 0; i < numlumps; ++i)
    {
        CheckLump(info, (const char *) dir + i * 16 + 8);
    }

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

// Rates how well an IWAD suits the PWAD. Returns 0 if it cannot be used.
static int ScoreIWAD(const char *name, const wadinfo_t *iwad,
                     const wadinfo_t *pwad)
{
    boolean commercial = iwad->has_map01;
    boolean doom1 = iwad->has_e1m1 && !iwad->has_map01;
    boolean shareware = doom1 && !iwad->has_e2m1 && !iwad->has_freedoom;
    boolean final_doom = NameContains(name, "plutonia")
                      || NameContains(name, "tnt");

    // Not a Doom IWAD, or a total conversion that PWADs are not made for.
    if (iwad->has_other_game || (!commercial && !doom1)
     || NameStartsWith(name, "heretic") || NameStartsWith(name, "hexen")
     || NameStartsWith(name, "strife") || NameStartsWith(name, "chex")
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
// letter case).
static char *FindDehackedPatch(const char *wad_path)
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

    for (i = 0; i < num_names && result == NULL; ++i)
    {
        const char *name = names[i];

        if (strlen(name) == base_len + 4
         && !strncasecmp(name, wad_name, base_len)
         && (!strcasecmp(name + base_len, ".deh")
          || !strcasecmp(name + base_len, ".bex")))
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
        content->iwad = M_StringDuplicate(path);
        content->pack = PackForIWAD(path);
        content->deh = FindDehackedPatch(path);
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
        M_snprintf(error, error_len,
                   "No compatible IWAD found for %s. Put the IWAD it needs "
                   "(%s) in the same folder, in the folder above it or in "
                   "<system>/aycdoom.",
                   M_BaseName(path),
                   info.has_mapxx ? "e.g. doom2.wad or freedoom2.wad" :
                   info.max_episode > 0 ? "e.g. doom.wad or freedoom1.wad" :
                                          "e.g. doom2.wad or doom.wad");
        return false;
    }

    content->iwad = best.path;
    content->pack = PackForIWAD(best.path);
    content->pwad = M_StringDuplicate(path);
    content->deh = FindDehackedPatch(path);

    return true;
}

void LR_FreeContent(lr_content_t *content)
{
    free(content->iwad);
    free(content->pwad);
    free(content->deh);
    memset(content, 0, sizeof(*content));
}
