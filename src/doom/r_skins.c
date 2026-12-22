//
// AYCDoom: Doom Legacy skins. See r_skins.h.
//
// An S_SKIN lump holds lines of "key = value":
//
//   name = terminator          the skin's name
//   face = STT                 status bar faces: STTST00 for STFST00...
//   sprite = TERM              the sprite name (ZDoom); without it, the
//                              name of the lump after S_SKIN (Doom Legacy)
//   dsplpain = dsterpai        a sound of the player, and the lump that
//                              replaces it in the skin's WAD
//   game = doom                the game the skin is for (ZDoom)
//
// The player sprites, face graphics and sounds follow the S_SKIN lump in
// the same WAD file, up to the next S_SKIN lump (a WAD can hold several
// skins).
//
// A skin's WAD file is added to the lump directory with its lump names
// hidden: no lump of a skin can replace a lump of the game or of another
// skin, and its lumps are only found through the skin.
//

#ifdef __LIBRETRO__

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "crispy.h"
#include "deh_str.h"
#include "doomstat.h"
#include "freedoom_playpal.h"
#include "i_glob.h"
#include "i_sound.h"
#include "i_swap.h"
#include "i_system.h"
#include "m_misc.h"
#include "p_local.h"
#include "r_local.h"
#include "r_skins.h"
#include "sounds.h"
#include "v_patch.h"
#include "w_file.h"
#include "w_wad.h"
#include "z_zone.h"

// ---------------------------------------------------------------------
// S_SKIN lumps
// ---------------------------------------------------------------------

// The sounds that a skin can replace. "dsjump" and "dsouch" are Doom
// Legacy's own sounds, which Doom does not have.
static const struct
{
    const char *key;
    int sfx_id;
} skin_sound_keys[] =
{
    { "dsplpain", sfx_plpain },
    { "dspldeth", sfx_pldeth },
    { "dspdiehi", sfx_pdiehi },
    { "dsoof",    sfx_oof },
    { "dsnoway",  sfx_noway },
    { "dsslop",   sfx_slop },
    { "dspunch",  sfx_punch },
    { "dsradio",  sfx_radio },
    { "dsjump",   sfx_None },
    { "dsouch",   sfx_None },
};

#define NUM_SKIN_SOUNDS arrlen(skin_sound_keys)

// An S_SKIN lump larger than this is no skin.
#define MAX_SKIN_LUMP_SIZE 65536

typedef struct
{
    char name[SKIN_NAME_LEN];       // as given (may be empty)
    char face[4];                   // face prefix (may be empty)
    char sprite[5];                 // sprite name (may be empty)
    boolean other_game;             // "game = heretic"...
    char sounds[NUM_SKIN_SOUNDS][9];
} skininfo_t;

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

static void ParseSkinLump(const char *text, size_t len, skininfo_t *info)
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
                if (!strcasecmp(key, skin_sound_keys[i].key))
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
    char name[SKIN_NAME_LEN];
    char base[SKIN_NAME_LEN];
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
            char numbered[SKIN_NAME_LEN];

            M_snprintf(numbered, sizeof(numbered), "%s %d", base,
                       ordinal + 1);
            M_StringCopy(base, numbered, sizeof(base));
        }

        src = Trim(base);
    }

    for (i = 0; src[i] != '\0' && n + 1 < SKIN_NAME_LEN; i++)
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

typedef void (*skin_found_t)(const char *value, const char *label,
                             const char *path, int ordinal, void *data);

static unsigned int ReadLE32(const byte *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned int) p[3] << 24);
}

static boolean IsSkinLumpName(const char *name)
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

        if (!IsSkinLumpName((const char *) entry + 8))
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
            ParseSkinLump(text, size, &info);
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
    char (*values)[SKIN_NAME_LEN];
    int numvalues;
    int maxvalues;
} listing_t;

static void ListSkin(const skininfo_t *info, const char *path, int ordinal,
                     void *data)
{
    listing_t *listing = data;
    char label[SKIN_NAME_LEN];
    char value[SKIN_NAME_LEN];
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

    if (value[0] == '\0' || !strcmp(value, SKIN_DEFAULT_NAME))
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
                 SKIN_NAME_LEN);
    listing->found(value, label, path, ordinal, listing->data);
}

static int ListSkinsOfFolder(const char *dir, skin_found_t found,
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
    skin_list_cb_t callback;
    void *data;
} public_listing_t;

static void ListedSkin(const char *value, const char *label,
                       const char *path, int ordinal, void *data)
{
    public_listing_t *listing = data;

    listing->callback(value, label, listing->data);
}

int R_ListSkins(const char *dir, skin_list_cb_t callback, void *data)
{
    public_listing_t listing = { callback, data };

    return ListSkinsOfFolder(dir, ListedSkin, &listing);
}

// ---------------------------------------------------------------------
// Loading skins
// ---------------------------------------------------------------------

typedef struct
{
    char *path;
    int first;                  // its first lump
    int numlumps;
    char (*names)[8];           // its lump names, hidden in lumpinfo
} skinfile_t;

typedef struct
{
    char name[SKIN_NAME_LEN];   // lower case
    char *path;
    int ordinal;                // which S_SKIN lump of the file

    int state;                  // 0: not loaded, 1: loaded, -1: failed
    skinfile_t *file;
    int first, end;             // the skin's own lumps
    char face[4];
    spritedef_t sprites;        // numframes 0: none
    int numsounds;
    int sound_ids[NUM_SKIN_SOUNDS];
    sfxinfo_t sounds[NUM_SKIN_SOUNDS];
} skin_t;

static skin_t *skins;
static int numskins;
static skinfile_t **skinfiles;
static int numskinfiles;

static char wanted_skin[MAXPLAYERS][SKIN_NAME_LEN];
static int player_skin[MAXPLAYERS];     // index in skins[] + 1, 0: none
static boolean skins_ready;
static int sprite_arrays_size;

// A name that no lump lookup asks for.
static const char hidden_lump_name[8] = { '\x01' };

static const char *SkinLumpName(const skinfile_t *file, int lump)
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

static skinfile_t *GetSkinFile(const char *path)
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

// The last lump of this name among the skin's own lumps, else in the rest
// of its file; -1 if none.
static int FindSkinLump(const skin_t *skin, const char *name)
{
    const skinfile_t *file = skin->file;
    int lump;

    for (lump = skin->end - 1; lump >= skin->first; lump--)
    {
        if (!strncasecmp(SkinLumpName(file, lump), name, 8))
        {
            return lump;
        }
    }

    for (lump = file->first + file->numlumps - 1; lump >= file->first;
         lump--)
    {
        if (!strncasecmp(SkinLumpName(file, lump), name, 8))
        {
            return lump;
        }
    }

    return -1;
}

// A graphic in Doom's patch format, with all of its columns in the lump.
static boolean IsPatchLump(int lump)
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

static boolean IsSoundLump(int lump)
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

static boolean IsMarkerName(const char *name)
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
static boolean IsSpriteFrameName(const char *name)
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

static void GrowSpriteArray(fixed_t **array, int oldsize, int newsize)
{
    fixed_t *grown = Z_Malloc(newsize * sizeof(fixed_t), PU_STATIC, NULL);

    memcpy(grown, *array, oldsize * sizeof(fixed_t));
    memset(grown + oldsize, 0, (newsize - oldsize) * sizeof(fixed_t));
    Z_Free(*array);
    *array = grown;
}

// Gives a skin's sprite lump the sizes that R_InitSpriteLumps() gives the
// game's sprites. Sprite frames keep lump numbers relative to the first
// sprite lump as shorts, which must reach the lump.
static boolean SetUpSpriteLump(int lump)
{
    const int index = lump - firstspritelump;
    const patch_t *patch;

    if (index < 0 || index > SHRT_MAX || !IsPatchLump(lump))
    {
        return false;
    }

    if (index >= sprite_arrays_size)
    {
        const int newsize = MAX(index + 1, (int) numlumps - firstspritelump);

        GrowSpriteArray(&spritewidth, sprite_arrays_size, newsize);
        GrowSpriteArray(&spriteoffset, sprite_arrays_size, newsize);
        GrowSpriteArray(&spritetopoffset, sprite_arrays_size, newsize);
        sprite_arrays_size = newsize;
    }

    patch = W_CacheLumpNum(lump, PU_CACHE);
    spritewidth[index] = SHORT(patch->width) << FRACBITS;
    spriteoffset[index] = SHORT(patch->leftoffset) << FRACBITS;
    spritetopoffset[index] = SHORT(patch->topoffset) << FRACBITS;

    return true;
}

// R_InstallSpriteLump() of r_things.c, leaving out what does not fit.
static void InstallSkinLump(spriteframe_t *frames, int *maxframe, int lump,
                            int frame, int rot, boolean flipped)
{
    const int rotation = (rot >= 'A') ? rot - 'A' + 10 : rot - '0';
    int r;

    if ((int) frame > *maxframe)
    {
        *maxframe = frame;
    }

    if (rotation == 0)
    {
        for (r = 0; r < 8; r++)
        {
            if (frames[frame].lump[r] == -1)
            {
                frames[frame].lump[r] = lump - firstspritelump;
                frames[frame].flip[r] = (byte) flipped;
                frames[frame].rotate = false;
            }
        }
        return;
    }

    if (frames[frame].lump[rotation - 1] != -1)
    {
        return;
    }

    frames[frame].lump[rotation - 1] = lump - firstspritelump;
    frames[frame].flip[rotation - 1] = (byte) flipped;
    frames[frame].rotate = true;
}

static boolean AddSkinFrames(const skin_t *skin, const char *prefix,
                             int from, int to, spriteframe_t *frames,
                             int *maxframe)
{
    boolean found = false;
    int lump;

    for (lump = from; lump < to; lump++)
    {
        char name[9];

        memcpy(name, SkinLumpName(skin->file, lump), 8);
        name[8] = '\0';
        M_ForceUppercase(name);

        if (strncmp(name, prefix, 4) || !IsSpriteFrameName(name)
         || !SetUpSpriteLump(lump))
        {
            continue;
        }

        InstallSkinLump(frames, maxframe, lump, name[4] - 'A', name[5],
                        false);

        if (name[6])
        {
            InstallSkinLump(frames, maxframe, lump, name[6] - 'A', name[7],
                            true);
        }

        found = true;
    }

    return found;
}

// The skin's player sprite. A frame that the skin lacks (or has without
// all of its rotations) is the game's own.
static void BuildSkinSprites(skin_t *skin, const char *spritename)
{
    const spritedef_t *def = &sprites[SPR_PLAY];
    const skinfile_t *file = skin->file;
    spriteframe_t frames[29];
    char prefix[5];
    int maxframe = -1;
    int numframes;
    int frame;
    int lump;

    if (spritename[0] != '\0')
    {
        M_StringCopy(prefix, spritename, sizeof(prefix));
    }
    else
    {
        // Doom Legacy: the lump after S_SKIN names the sprite.
        prefix[0] = '\0';

        for (lump = skin->first; lump < skin->end; lump++)
        {
            const char *name = SkinLumpName(file, lump);

            if (IsMarkerName(name) || W_LumpLength(lump) == 0)
            {
                continue;
            }

            if (IsSpriteFrameName(name))
            {
                memcpy(prefix, name, 4);
                prefix[4] = '\0';
                M_ForceUppercase(prefix);
            }
            break;
        }

        if (prefix[0] == '\0')
        {
            return;
        }
    }

    memset(frames, -1, sizeof(frames));

    if (!AddSkinFrames(skin, prefix, skin->first, skin->end, frames,
                       &maxframe))
    {
        AddSkinFrames(skin, prefix, file->first,
                      file->first + file->numlumps, frames, &maxframe);
    }

    if (maxframe < 0)
    {
        return;
    }

    for (frame = 0; frame <= maxframe; frame++)
    {
        int rotation;

        if (frames[frame].rotate != 1)
        {
            continue;
        }

        for (rotation = 0; rotation < 8; rotation++)
        {
            if (frames[frame].lump[rotation] == -1)
            {
                frames[frame].rotate = -1;
                break;
            }
        }

        if (frames[frame].rotate == -1)
        {
            continue;
        }

        frames[frame].rotate = 2;

        for ( ; rotation < 16; rotation++)
        {
            if (frames[frame].lump[rotation] == -1)
            {
                frames[frame].rotate = 1;
                break;
            }
        }
    }

    numframes = MAX(maxframe + 1, def->numframes);
    skin->sprites.spriteframes =
        Z_Malloc(numframes * sizeof(spriteframe_t), PU_STATIC, NULL);

    for (frame = 0; frame < numframes; frame++)
    {
        spriteframe_t *dest = &skin->sprites.spriteframes[frame];

        if (frame <= maxframe && frames[frame].rotate != -1)
        {
            *dest = frames[frame];
        }
        else if (frame < def->numframes)
        {
            *dest = def->spriteframes[frame];
        }
        else
        {
            memset(dest, -1, sizeof(*dest));
        }
    }

    skin->sprites.numframes = numframes;
}

static void LoadSkinSounds(skin_t *skin, const skininfo_t *info)
{
    size_t i;

    skin->numsounds = 0;

    for (i = 0; i < NUM_SKIN_SOUNDS; i++)
    {
        const int sfx_id = skin_sound_keys[i].sfx_id;
        const char *lumpname = info->sounds[i];
        sfxinfo_t *sfx;
        int lump;

        if (sfx_id == sfx_None || lumpname[0] == '\0'
         || (lump = FindSkinLump(skin, lumpname)) < 0 || !IsSoundLump(lump))
        {
            continue;
        }

        sfx = &skin->sounds[skin->numsounds];
        *sfx = S_sfx[sfx_id];
        sfx->link = NULL;
        sfx->lumpnum = lump;
        sfx->usefulness = 0;
        sfx->driver_data = NULL;
        M_StringCopy(sfx->name, strncasecmp(lumpname, "DS", 2) ? lumpname
                                                                : lumpname + 2,
                     sizeof(sfx->name));
        skin->sound_ids[skin->numsounds++] = sfx_id;
    }
}

static boolean LoadSkin(skin_t *skin)
{
    skinfile_t *file;
    skininfo_t info;
    char *text;
    int skinlump = -1;
    int count = 0;
    int len;
    int i;

    if ((file = GetSkinFile(skin->path)) == NULL)
    {
        printf("Skins: %s could not be read.\n", skin->path);
        return false;
    }

    for (i = 0; i < file->numlumps; i++)
    {
        if (IsSkinLumpName(file->names[i]) && count++ == skin->ordinal)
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
    ParseSkinLump(text, len, &info);
    free(text);

    skin->file = file;
    skin->first = skinlump + 1;
    skin->end = skin->first;

    while (skin->end < file->first + file->numlumps
        && !IsSkinLumpName(SkinLumpName(file, skin->end)))
    {
        skin->end++;
    }

    M_StringCopy(skin->face, info.face[0] != '\0' ? info.face : "STF",
                 sizeof(skin->face));
    BuildSkinSprites(skin, info.sprite);
    LoadSkinSounds(skin, &info);

    printf("Skins: \"%s\" from %s: %s sprites, face %s, %d sounds.\n",
           skin->name, M_BaseName(skin->path),
           skin->sprites.numframes ? "with" : "no", skin->face,
           skin->numsounds);

    return true;
}

static void ResolvePlayerSkin(int player)
{
    int i;

    player_skin[player] = 0;

    for (i = 0; i < numskins; i++)
    {
        if (!strcasecmp(skins[i].name, wanted_skin[player]))
        {
            break;
        }
    }

    if (i == numskins)
    {
        return;
    }

    if (skins[i].state == 0)
    {
        skins[i].state = LoadSkin(&skins[i]) ? 1 : -1;
    }

    if (skins[i].state > 0)
    {
        player_skin[player] = i + 1;
    }
}

static void AddSkin(const char *value, const char *label, const char *path,
                    int ordinal, void *data)
{
    skin_t *skin;

    skins = I_Realloc(skins, (numskins + 1) * sizeof(*skins));
    skin = &skins[numskins++];
    memset(skin, 0, sizeof(*skin));
    M_StringCopy(skin->name, value, sizeof(skin->name));
    skin->path = M_StringDuplicate(path);
    skin->ordinal = ordinal;
}

// ---------------------------------------------------------------------
// Skins > Preserve Original PLAYPAL
// ---------------------------------------------------------------------

// A skin's graphics are drawn for Doom's palette. With a game whose
// palette has other colors, each color of Doom's palette is drawn as the
// nearest color of the game's: the graphics go through a color
// translation (with the player's color applied first, as Doom would).

static boolean keep_doom_palette;
static int skin_palette_state;          // 0: to work out, 1: not needed,
                                        // 2: skin_translations[]
static byte skin_translations[MAXPLAYERS][256];  // by player color (0: green)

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

static void BuildSkinTranslations(void)
{
    const byte *gamepal = W_CacheLumpName(DEH_String("PLAYPAL"), PU_STATIC);
    byte map[256];
    boolean same = true;
    int i, color;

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

    if (same)
    {
        skin_palette_state = 1;
        return;
    }

    for (color = 0; color < MAXPLAYERS; color++)
    {
        for (i = 0; i < 256; i++)
        {
            const int doomcolor = color ? translationtables[(color - 1) * 256
                                                            + i]
                                        : i;

            skin_translations[color][i] = map[doomcolor];
        }
    }

    skin_palette_state = 2;
}

static boolean IsSkinLump(int lump)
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

void R_SetSkinDoomPalette(boolean on)
{
    keep_doom_palette = on;
}

byte *R_SkinTranslation(int lump, int color)
{
    if (!keep_doom_palette || !skins_ready || !IsSkinLump(lump))
    {
        return NULL;
    }

    if (skin_palette_state == 0)
    {
        BuildSkinTranslations();
    }

    return skin_palette_state == 2 ? skin_translations[BETWEEN(0, MAXPLAYERS - 1, color)]
                                   : NULL;
}

// ---------------------------------------------------------------------

void R_InitSkins(const char *dir)
{
    int i;

    for (i = 0; i < numskins; i++)
    {
        free(skins[i].path);
    }

    free(skins);
    skins = NULL;
    numskins = 0;
    skinfiles = NULL;
    numskinfiles = 0;
    skins_ready = false;
    skin_palette_state = 0;
    memset(player_skin, 0, sizeof(player_skin));

    // As with the autoload folders, the shareware game gets no skins.
    if (dir == NULL || gamemode == shareware)
    {
        return;
    }

    ListSkinsOfFolder(dir, AddSkin, NULL);
    printf("R_InitSkins: %d skin%s in %s\n", numskins,
           numskins == 1 ? "" : "s", dir);
}

void R_SkinsReady(void)
{
    int i;

    skins_ready = true;
    sprite_arrays_size = numspritelumps;

    for (i = 0; i < MAXPLAYERS; i++)
    {
        ResolvePlayerSkin(i);
    }
}

void R_SetPlayerSkin(int player, const char *name)
{
    if (player < 0 || player >= MAXPLAYERS)
    {
        return;
    }

    M_StringCopy(wanted_skin[player], name, sizeof(wanted_skin[player]));

    if (skins_ready)
    {
        ResolvePlayerSkin(player);
    }
}

int R_PlayerSkinId(int player)
{
    return (player >= 0 && player < MAXPLAYERS) ? player_skin[player] : 0;
}

static const skin_t *PlayerSkin(int player)
{
    if (player < 0 || player >= MAXPLAYERS || player_skin[player] == 0)
    {
        return NULL;
    }

    return &skins[player_skin[player] - 1];
}

int R_MobjSkinPlayer(const mobj_t *mo)
{
    if (mo->player != NULL)
    {
        return mo->player - players;
    }

    if (mo->skinplayer > 0 && mo->skinplayer <= MAXPLAYERS)
    {
        return mo->skinplayer - 1;
    }

    return -1;
}

spritedef_t *R_PlayerSprites(int sprite, int frame, int player)
{
    const skin_t *skin;

    if (sprite == SPR_PLAY && (skin = PlayerSkin(player)) != NULL
     && frame < skin->sprites.numframes)
    {
        return (spritedef_t *) &skin->sprites;
    }

    return &sprites[sprite];
}

int R_SkinFaceLump(int player, const char *facename)
{
    const skin_t *skin = PlayerSkin(player);
    char name[9];
    int lump;

    if (skin == NULL || strncasecmp(facename, "STF", 3))
    {
        return -1;
    }

    M_snprintf(name, sizeof(name), "%s%s", skin->face, facename + 3);
    lump = FindSkinLump(skin, name);

    return (lump >= 0 && IsPatchLump(lump)) ? lump : -1;
}

sfxinfo_t *R_SkinSound(int player, int sfx_id)
{
    skin_t *skin = (skin_t *) PlayerSkin(player);
    int i;

    // The skins' sounds are digital ones.
    if (skin == NULL || snd_sfxdevice == SNDDEVICE_PCSPEAKER)
    {
        return NULL;
    }

    for (i = 0; i < skin->numsounds; i++)
    {
        if (skin->sound_ids[i] == sfx_id)
        {
            return &skin->sounds[i];
        }
    }

    return NULL;
}

int R_SoundOriginPlayer(const void *origin)
{
    const mobj_t *mo = origin;
    int i;

    if (origin == NULL)
    {
        return -1;
    }

    for (i = 0; i < MAXPLAYERS; i++)
    {
        if (playeringame[i]
         && (origin == players[i].mo || origin == players[i].so))
        {
            return i;
        }
    }

    // A voodoo doll, or a corpse that a player left behind when
    // respawning. (Sector sound origins are no mobjs: they do not run
    // P_MobjThinker.)
    if (mo->thinker.function.acp1 == (actionf_p1) P_MobjThinker)
    {
        return R_MobjSkinPlayer(mo);
    }

    return -1;
}

#endif // __LIBRETRO__
