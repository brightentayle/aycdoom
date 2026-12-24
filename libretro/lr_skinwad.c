//
// AYCDoom: the WAD files of skins. See lr_skinwad.h.
//

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "doom/freedoom_playpal.h"
#include "deh_str.h"
#include "i_glob.h"
#include "i_swap.h"
#include "i_system.h"
#include "m_misc.h"
#include "v_patch.h"
#include "w_file.h"
#include "w_wad.h"
#include "z_zone.h"

#include "lr_skinwad.h"

const char *const skinwad_sound_keys[NUM_SKIN_SOUNDS] =
{
    "dsplpain", "dspldeth", "dspdiehi", "dsoof", "dsnoway",
    "dsslop", "dspunch", "dsradio", "dsjump", "dsouch",
};

#define MAX_SKIN_LUMP_SIZE SKINWAD_MAX_SKIN_LUMP_SIZE

static skinfile_t **skinfiles;
static int numskinfiles;

// ---------------------------------------------------------------------
// S_SKIN lumps
// ---------------------------------------------------------------------

static char *Trim(char *s)
{
    char *end;

    while (*s == ' ' || *s == '\t')
    {
        s++;
    }

    end = s + strlen(s);

    while (end > s && isspace((unsigned char) end[-1]))
    {
        *--end = '\0';
    }

    return s;
}

// The first word of a value, in upper case.
static void CopyWord(char *dest, size_t size, const char *src)
{
    size_t i;

    for (i = 0; src[i] != '\0' && !isspace((unsigned char) src[i])
             && i + 1 < size; i++)
    {
        dest[i] = toupper((unsigned char) src[i]);
    }

    dest[i] = '\0';
}

void SkinWad_ParseSkinLump(const char *text, size_t len, skininfo_t *info)
{
    char line[256];
    size_t pos = 0;

    memset(info, 0, sizeof(*info));

    while (pos < len)
    {
        size_t n = 0;
        char *key;
        char *value;
        char *p;
        size_t i;

        while (pos < len && text[pos] != '\n' && text[pos] != '\r')
        {
            if (n + 1 < sizeof(line))
            {
                line[n++] = text[pos] != '\0' ? text[pos] : ' ';
            }
            pos++;
        }

        while (pos < len && (text[pos] == '\n' || text[pos] == '\r'))
        {
            pos++;
        }

        line[n] = '\0';

        if ((p = strstr(line, "//")) != NULL)
        {
            *p = '\0';
        }

        if ((p = strchr(line, '=')) == NULL)
        {
            continue;
        }

        *p = '\0';
        key = Trim(line);
        value = Trim(p + 1);

        if (*value == '"')
        {
            value++;

            if ((p = strchr(value, '"')) != NULL)
            {
                *p = '\0';
            }
        }

        if (!strcasecmp(key, "name"))
        {
            M_StringCopy(info->name, value, sizeof(info->name));
        }
        else if (!strcasecmp(key, "face"))
        {
            CopyWord(info->face, sizeof(info->face), value);
        }
        else if (!strcasecmp(key, "sprite"))
        {
            CopyWord(info->sprite, sizeof(info->sprite), value);
        }
        else if (!strcasecmp(key, "game"))
        {
            char game[16];

            CopyWord(game, sizeof(game), value);
            info->other_game = game[0] != '\0' && strcasecmp(game, "DOOM");
        }
        else
        {
            for (i = 0; i < NUM_SKIN_SOUNDS; i++)
            {
                if (!strcasecmp(key, skinwad_sound_keys[i]))
                {
                    CopyWord(info->sounds[i], sizeof(info->sounds[i]),
                             value);
                }
            }
        }
    }
}

// The name shown for a skin: what its S_SKIN lump says, else the name of
// its file. Characters that would not do in an option value are replaced.
static void SkinLabel(char *label, const skininfo_t *info, const char *path,
                      int ordinal)
{
    char name[LR_SKIN_NAME_LEN];
    char base[LR_SKIN_NAME_LEN];
    const char *src;
    size_t i;
    size_t n = 0;

    M_StringCopy(name, info->name, sizeof(name));
    src = Trim(name);

    if (src[0] == '\0')
    {
        char *dot;

        M_StringCopy(base, M_BaseName(path), sizeof(base));

        if ((dot = strrchr(base, '.')) != NULL)
        {
            *dot = '\0';
        }

        if (ordinal > 0)
        {
            char numbered[LR_SKIN_NAME_LEN];

            M_snprintf(numbered, sizeof(numbered), "%s %d", base,
                       ordinal + 1);
            M_StringCopy(base, numbered, sizeof(base));
        }

        src = Trim(base);
    }

    for (i = 0; src[i] != '\0' && n + 1 < LR_SKIN_NAME_LEN; i++)
    {
        const unsigned char c = src[i];

        label[n++] = (isalnum(c) || strchr(" -_.!'()+&,", c) != NULL)
                   ? (char) c : '_';
    }

    label[n] = '\0';
}

// ---------------------------------------------------------------------
// Listing the skins of a folder
// ---------------------------------------------------------------------

static unsigned int ReadLE32(const byte *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned int) p[3] << 24);
}

boolean SkinWad_IsSkinLumpName(const char *name)
{
    return !strncasecmp(name, "S_SKIN", 8);
}

// Calls `found` for each S_SKIN lump of a WAD file, with its ordinal
// among the file's S_SKIN lumps.
static void ReadSkinsOfFile(const char *path,
                            void (*found)(const skininfo_t *info,
                                          const char *path, int ordinal,
                                          void *data),
                            void *data)
{
    FILE *f;
    byte header[12];
    byte *dir = NULL;
    unsigned int numentries;
    unsigned int dirpos;
    long filelen;
    unsigned int i;
    int ordinal = 0;

    if ((f = M_fopen(path, "rb")) == NULL)
    {
        return;
    }

    if (fseek(f, 0, SEEK_END) != 0 || (filelen = ftell(f)) < 12
     || fseek(f, 0, SEEK_SET) != 0
     || fread(header, 1, sizeof(header), f) != sizeof(header)
     || (memcmp(header, "PWAD", 4) && memcmp(header, "IWAD", 4)))
    {
        fclose(f);
        return;
    }

    numentries = ReadLE32(header + 4);
    dirpos = ReadLE32(header + 8);

    if (numentries == 0 || numentries > 65536
     || dirpos > (unsigned long) filelen
     || numentries * 16 > (unsigned long) filelen - dirpos
     || (dir = malloc(numentries * 16)) == NULL
     || fseek(f, dirpos, SEEK_SET) != 0
     || fread(dir, 16, numentries, f) != numentries)
    {
        free(dir);
        fclose(f);
        return;
    }

    for (i = 0; i < numentries; i++)
    {
        const byte *entry = dir + i * 16;
        const unsigned int pos = ReadLE32(entry);
        const unsigned int size = ReadLE32(entry + 4);
        char *text;
        skininfo_t info;

        if (!SkinWad_IsSkinLumpName((const char *) entry + 8))
        {
            continue;
        }

        ordinal++;

        if (size > MAX_SKIN_LUMP_SIZE || pos > (unsigned long) filelen
         || size > (unsigned long) filelen - pos
         || (text = malloc(size + 1)) == NULL)
        {
            continue;
        }

        if (fseek(f, pos, SEEK_SET) == 0 && fread(text, 1, size, f) == size)
        {
            SkinWad_ParseSkinLump(text, size, &info);
            found(&info, path, ordinal - 1, data);
        }

        free(text);
    }

    free(dir);
    fclose(f);
}

typedef struct
{
    skin_found_t found;
    void *data;
    char (*values)[LR_SKIN_NAME_LEN];
    int numvalues;
    int maxvalues;
} listing_t;

static void ListSkin(const skininfo_t *info, const char *path, int ordinal,
                     void *data)
{
    listing_t *listing = data;
    char label[LR_SKIN_NAME_LEN];
    char value[LR_SKIN_NAME_LEN];
    int i;

    if (info->other_game)
    {
        printf("Skins: %s: a skin for another game.\n", M_BaseName(path));
        return;
    }

    SkinLabel(label, info, path, ordinal);

    for (i = 0; label[i] != '\0'; i++)
    {
        value[i] = tolower((unsigned char) label[i]);
    }

    value[i] = '\0';

    if (value[0] == '\0' || !strcmp(value, SKINWAD_DEFAULT_NAME))
    {
        printf("Skins: %s: no usable skin name.\n", M_BaseName(path));
        return;
    }

    for (i = 0; i < listing->numvalues; i++)
    {
        if (!strcmp(listing->values[i], value))
        {
            printf("Skins: %s: there is already a skin named \"%s\".\n",
                   M_BaseName(path), label);
            return;
        }
    }

    if (listing->numvalues == listing->maxvalues)
    {
        listing->maxvalues = listing->maxvalues ? listing->maxvalues * 2 : 16;
        listing->values = I_Realloc(listing->values,
                                    listing->maxvalues
                                    * sizeof(*listing->values));
    }

    M_StringCopy(listing->values[listing->numvalues++], value,
                 LR_SKIN_NAME_LEN);
    listing->found(value, label, path, ordinal, listing->data);
}

int SkinWad_ListFolder(const char *dir, skin_found_t found,
                             void *data)
{
    listing_t listing = { found, data, NULL, 0, 0 };
    glob_t *glob;
    const char *path;

    if (dir == NULL
     || (glob = I_StartMultiGlob(dir, GLOB_FLAG_NOCASE | GLOB_FLAG_SORTED,
                                 "*.wad", NULL)) == NULL)
    {
        return 0;
    }

    while ((path = I_NextGlob(glob)) != NULL)
    {
        ReadSkinsOfFile(path, ListSkin, &listing);
    }

    I_EndGlob(glob);
    free(listing.values);

    return listing.numvalues;
}

typedef struct
{
    lr_skin_list_cb_t callback;
    void *data;
} public_listing_t;

static void ListedSkin(const char *value, const char *label,
                       const char *path, int ordinal, void *data)
{
    public_listing_t *listing = data;

    listing->callback(value, label, listing->data);
}

int SkinWad_List(const char *dir, lr_skin_list_cb_t callback, void *data)
{
    public_listing_t listing = { callback, data };

    return SkinWad_ListFolder(dir, ListedSkin, &listing);
}

// ---------------------------------------------------------------------
// Skin files in the lump directory
// ---------------------------------------------------------------------

// A name that no lump lookup asks for.
static const char hidden_lump_name[8] = { '\x01' };

const char *SkinWad_LumpName(const skinfile_t *file, int lump)
{
    return file->names[lump - file->first];
}

// Adds a WAD file to the lump directory, its lump names hidden. Nothing
// fatal: a file that is no WAD file is left out.
static skinfile_t *LoadSkinFile(const char *path)
{
    wad_file_t *wad;
    byte header[12];
    byte *dir;
    unsigned int numentries;
    unsigned int dirpos;
    lumpinfo_t *filelumps;
    skinfile_t *file;
    unsigned int i;

    if ((wad = W_OpenFile(path)) == NULL)
    {
        return NULL;
    }

    if (wad->length < sizeof(header)
     || W_Read(wad, 0, header, sizeof(header)) != sizeof(header)
     || (memcmp(header, "PWAD", 4) && memcmp(header, "IWAD", 4)))
    {
        W_CloseFile(wad);
        return NULL;
    }

    numentries = ReadLE32(header + 4);
    dirpos = ReadLE32(header + 8);

    if (numentries == 0 || numentries > 65536 || dirpos > wad->length
     || numentries * 16 > wad->length - dirpos)
    {
        W_CloseFile(wad);
        return NULL;
    }

    dir = malloc(numentries * 16);
    filelumps = calloc(numentries, sizeof(lumpinfo_t));
    file = calloc(1, sizeof(*file));

    if (dir == NULL || filelumps == NULL || file == NULL
     || (file->names = malloc(numentries * sizeof(*file->names))) == NULL
     || W_Read(wad, dirpos, dir, numentries * 16) != numentries * 16)
    {
        if (file != NULL)
        {
            free(file->names);
        }
        free(file);
        free(filelumps);
        free(dir);
        W_CloseFile(wad);
        return NULL;
    }

    file->path = M_StringDuplicate(path);
    file->first = numlumps;
    file->numlumps = numentries;

    lumpinfo = I_Realloc(lumpinfo,
                         (numlumps + numentries) * sizeof(lumpinfo_t *));

    for (i = 0; i < numentries; i++)
    {
        const byte *entry = dir + i * 16;
        lumpinfo_t *lump_p = &filelumps[i];
        unsigned int pos = ReadLE32(entry);
        unsigned int size = ReadLE32(entry + 4);

        if (pos > wad->length || size > wad->length - pos)
        {
            pos = size = 0;
        }

        memcpy(file->names[i], entry + 8, 8);

        lump_p->wad_file = wad;
        lump_p->position = pos;
        lump_p->size = size;
        lump_p->cache = NULL;
        lump_p->next = -1;
        memcpy(lump_p->name, hidden_lump_name, 8);
        lumpinfo[numlumps + i] = lump_p;
    }

    numlumps += numentries;
    free(dir);

    // The hash table goes by the number of lumps.
    W_GenerateHashTable();

    skinfiles = I_Realloc(skinfiles, (numskinfiles + 1) * sizeof(*skinfiles));
    skinfiles[numskinfiles++] = file;

    return file;
}

skinfile_t *SkinWad_GetFile(const char *path)
{
    int i;

    for (i = 0; i < numskinfiles; i++)
    {
        if (!strcmp(skinfiles[i]->path, path))
        {
            return skinfiles[i];
        }
    }

    return LoadSkinFile(path);
}

void SkinWad_Reset(void)
{
    int i;

    // The files stay in the lump directory (with the game's lumps), only
    // the list of them starts again.
    for (i = 0; i < numskinfiles; i++)
    {
        free(skinfiles[i]->names);
        free(skinfiles[i]->path);
        free(skinfiles[i]);
    }

    free(skinfiles);
    skinfiles = NULL;
    numskinfiles = 0;
}

boolean SkinWad_FindSkin(const skinfile_t *file, int ordinal,
                         skininfo_t *info, int *first, int *end)
{
    char *text;
    int skinlump = -1;
    int count = 0;
    int len;
    int i;

    for (i = 0; i < file->numlumps; i++)
    {
        if (SkinWad_IsSkinLumpName(file->names[i]) && count++ == ordinal)
        {
            skinlump = file->first + i;
            break;
        }
    }

    if (skinlump < 0 || (len = W_LumpLength(skinlump)) > MAX_SKIN_LUMP_SIZE
     || (text = malloc(len + 1)) == NULL)
    {
        return false;
    }

    W_ReadLump(skinlump, text);
    SkinWad_ParseSkinLump(text, len, info);
    free(text);

    *first = skinlump + 1;
    *end = *first;

    while (*end < file->first + file->numlumps
        && !SkinWad_IsSkinLumpName(SkinWad_LumpName(file, *end)))
    {
        (*end)++;
    }

    return true;
}

int SkinWad_FindLump(const skinfile_t *file, int first, int end,
                     const char *name)
{
    int lump;

    for (lump = end - 1; lump >= first; lump--)
    {
        if (!strncasecmp(SkinWad_LumpName(file, lump), name, 8))
        {
            return lump;
        }
    }

    for (lump = file->first + file->numlumps - 1; lump >= file->first;
         lump--)
    {
        if (!strncasecmp(SkinWad_LumpName(file, lump), name, 8))
        {
            return lump;
        }
    }

    return -1;
}

boolean SkinWad_SpriteName(const skinfile_t *file, int first, int end,
                           const char *spritekey, char prefix[5])
{
    int lump;

    if (spritekey[0] != '\0')
    {
        M_StringCopy(prefix, spritekey, 5);
        return true;
    }

    // Doom Legacy: the lump after S_SKIN names the sprite.
    prefix[0] = '\0';

    for (lump = first; lump < end; lump++)
    {
        const char *name = SkinWad_LumpName(file, lump);

        if (SkinWad_IsMarkerName(name) || W_LumpLength(lump) == 0)
        {
            continue;
        }

        if (SkinWad_IsSpriteFrameName(name))
        {
            memcpy(prefix, name, 4);
            prefix[4] = '\0';
            M_ForceUppercase(prefix);
        }
        break;
    }

    return prefix[0] != '\0';
}

// ---------------------------------------------------------------------
// Lumps
// ---------------------------------------------------------------------

// A graphic in Doom's patch format, with all of its columns in the lump.
boolean SkinWad_IsPatchLump(int lump)
{
    const int size = W_LumpLength(lump);
    const patch_t *patch;
    int width;
    int height;
    int i;

    if (size < 8)
    {
        return false;
    }

    patch = W_CacheLumpNum(lump, PU_CACHE);
    width = SHORT(patch->width);
    height = SHORT(patch->height);

    if (width <= 0 || height <= 0 || width > 4096 || height > 4096
     || size < 8 + 4 * width)
    {
        return false;
    }

    for (i = 0; i < width; i++)
    {
        const unsigned int ofs = LONG(patch->columnofs[i]);

        if (ofs >= (unsigned int) size)
        {
            return false;
        }
    }

    return true;
}

boolean SkinWad_IsSoundLump(int lump)
{
    const int size = W_LumpLength(lump);
    const byte *data;

    if (size < 8)
    {
        return false;
    }

    data = W_CacheLumpNum(lump, PU_CACHE);

    return (data[0] == 3 && data[1] == 0)
        || (size > 44 && !memcmp(data, "RIFF", 4)
                      && !memcmp(data + 8, "WAVEfmt ", 8));
}

boolean SkinWad_IsMarkerName(const char *name)
{
    char buf[9];

    memcpy(buf, name, 8);
    buf[8] = '\0';

    return strstr(buf, "_START") != NULL || strstr(buf, "_END") != NULL;
}

static boolean IsFrameChar(int c)
{
    return c >= 'A' && c - 'A' < 29;
}

static boolean IsRotationChar(int c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'G');
}

// A sprite lump name: 4 characters, a frame and a rotation, and maybe a
// second frame and rotation (drawn flipped).
boolean SkinWad_IsSpriteFrameName(const char *name)
{
    char buf[9];
    size_t len;

    memcpy(buf, name, 8);
    buf[8] = '\0';
    M_ForceUppercase(buf);
    len = strlen(buf);

    return (len == 6 || len == 8)
        && IsFrameChar(buf[4]) && IsRotationChar(buf[5])
        && (len == 6 || (IsFrameChar(buf[6]) && IsRotationChar(buf[7])));
}

boolean SkinWad_IsSkinLump(int lump)
{
    int i;

    for (i = 0; i < numskinfiles; i++)
    {
        if (lump >= skinfiles[i]->first
         && lump < skinfiles[i]->first + skinfiles[i]->numlumps)
        {
            return true;
        }
    }

    return false;
}

// ---------------------------------------------------------------------
// Colors
// ---------------------------------------------------------------------

// How far a color of the game's palette may be from Doom's, as the sum of
// the squares of its red, green and blue differences, and still stand for
// it: the same palette, as near as matters.
#define SAME_COLOR_DISTANCE 48

static int ColorDistance(const byte *a, const byte *b)
{
    const int dr = a[0] - b[0];
    const int dg = a[1] - b[1];
    const int db = a[2] - b[2];

    return dr * dr + dg * dg + db * db;
}

boolean SkinWad_DoomColors(byte map[256])
{
    const byte *gamepal = W_CacheLumpName(DEH_String("PLAYPAL"), PU_STATIC);
    boolean same = true;
    int i;

    for (i = 0; i < 256; i++)
    {
        const byte *want = &freedoom_playpal[i * 3];
        int best = i;
        int bestdist = ColorDistance(want, &gamepal[i * 3]);
        int j;

        if (bestdist > SAME_COLOR_DISTANCE)
        {
            for (j = 0; j < 256 && bestdist > 0; j++)
            {
                const int dist = ColorDistance(want, &gamepal[j * 3]);

                if (dist < bestdist)
                {
                    best = j;
                    bestdist = dist;
                }
            }
        }

        map[i] = best;
        same &= (best == i);
    }

    W_ReleaseLumpName(DEH_String("PLAYPAL"));

    return same;
}

// Doom's player colors: player 1's green, which Doom's translations change.
#define DOOM_RAMP_FIRST 112
#define DOOM_RAMP_LAST  127

static int Lightness(const byte *rgb)
{
    return rgb[0] * 299 + rgb[1] * 587 + rgb[2] * 114;
}

// The colors first to last of a palette, darkest first.
static int SortedRamp(const byte *pal, int first, int last, int *order)
{
    const int n = last - first + 1;
    int i, j;

    for (i = 0; i < n; i++)
    {
        const int color = first + i;

        for (j = i; j > 0
             && Lightness(&pal[order[j - 1] * 3]) > Lightness(&pal[color * 3]);
             j--)
        {
            order[j] = order[j - 1];
        }
        order[j] = color;
    }

    return n;
}

// map[] of the colors of one ramp on those of another, the darkest on the
// darkest and the lightest on the lightest.
static void MapRamp(byte map[256], const byte *frompal, int from_first,
                    int from_last, const byte *topal, int to_first,
                    int to_last)
{
    int from[256], to[256];
    const int nfrom = SortedRamp(frompal, from_first, from_last, from);
    const int nto = SortedRamp(topal, to_first, to_last, to);
    int i;

    for (i = 0; i < nfrom; i++)
    {
        map[from[i]] = to[nfrom > 1 ? (i * (nto - 1) + (nfrom - 1) / 2)
                                      / (nfrom - 1)
                                    : nto / 2];
    }
}

static boolean InRanges(int color, const int *ranges)
{
    for (; ranges[0] >= 0; ranges += 2)
    {
        if (color >= ranges[0] && color <= ranges[1])
        {
            return true;
        }
    }

    return false;
}

boolean SkinWad_PlayerColors(byte map[256], const int *ranges)
{
    const byte *gamepal = W_CacheLumpName(DEH_String("PLAYPAL"), PU_STATIC);
    boolean same = true;
    int i, j;

    for (i = 0; i < 256; i++)
    {
        const byte *want = &freedoom_playpal[i * 3];
        int best = -1;
        int bestdist = 0;

        if (i >= DOOM_RAMP_FIRST && i <= DOOM_RAMP_LAST)
        {
            continue;
        }

        for (j = 0; j < 256; j++)
        {
            const int dist = ColorDistance(want, &gamepal[j * 3]);

            if (!InRanges(j, ranges) && (best < 0 || dist < bestdist
                                         || (dist == bestdist && j == i)))
            {
                best = j;
                bestdist = dist;
            }
        }

        map[i] = best;
    }

    MapRamp(map, freedoom_playpal, DOOM_RAMP_FIRST, DOOM_RAMP_LAST,
            gamepal, ranges[0], ranges[1]);

    W_ReleaseLumpName(DEH_String("PLAYPAL"));

    for (i = 0; i < 256; i++)
    {
        same &= (map[i] == i);
    }

    return same;
}

void SkinWad_RampColors(byte map[256], int from_first, int from_last,
                        int to_first, int to_last)
{
    const byte *gamepal = W_CacheLumpName(DEH_String("PLAYPAL"), PU_STATIC);
    int i;

    for (i = 0; i < 256; i++)
    {
        map[i] = i;
    }

    MapRamp(map, gamepal, from_first, from_last, gamepal, to_first, to_last);

    W_ReleaseLumpName(DEH_String("PLAYPAL"));
}

// A recolored lump reads from memory, as if from a memory-mapped file:
// W_CacheLumpNum() hands out the data itself, which nothing purges.
static size_t MemoryRead(wad_file_t *file, unsigned int offset,
                         void *buffer, size_t buffer_len)
{
    if (offset >= file->length)
    {
        return 0;
    }

    if (buffer_len > file->length - offset)
    {
        buffer_len = file->length - offset;
    }

    memcpy(buffer, file->mapped + offset, buffer_len);

    return buffer_len;
}

static void MemoryClose(wad_file_t *file)
{
    free(file->mapped);
    free(file);
}

static wad_file_class_t memory_wad_file =
{
    NULL,
    MemoryClose,
    MemoryRead,
};

void SkinWad_RecolorPatch(int lump, const byte map[256])
{
    lumpinfo_t *info = lumpinfo[lump];
    const unsigned int size = W_LumpLength(lump);
    wad_file_t *wad;
    byte *data;
    int width;
    int x;

    if (info->wad_file->file_class == &memory_wad_file
     || !SkinWad_IsPatchLump(lump))
    {
        return;
    }

    data = malloc(size);
    wad = calloc(1, sizeof(*wad));

    if (data == NULL || wad == NULL)
    {
        free(data);
        free(wad);
        return;
    }

    W_ReadLump(lump, data);
    width = SHORT(((const patch_t *) data)->width);

    // Each column: posts of a top, a length, a byte, the pixels and a
    // byte, up to a top of 0xff.
    for (x = 0; x < width; x++)
    {
        unsigned int ofs = LONG(((const patch_t *) data)->columnofs[x]);

        while (ofs + 3 < size && data[ofs] != 0xff)
        {
            const unsigned int len = data[ofs + 1];
            unsigned int i;

            for (i = 0; i < len && ofs + 3 + i < size; i++)
            {
                data[ofs + 3 + i] = map[data[ofs + 3 + i]];
            }

            ofs += len + 4;
        }
    }

    if (info->cache != NULL)
    {
        Z_Free(info->cache);
        info->cache = NULL;
    }

    wad->file_class = &memory_wad_file;
    wad->mapped = data;
    wad->length = size;
    wad->path = NULL;
    info->wad_file = wad;
    info->position = 0;
    info->size = size;
}
