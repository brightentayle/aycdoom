//
// AYCDoom: Doom Legacy skins. See r_skins.h, and lr_skinwad.h for their
// S_SKIN lumps and WAD files.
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

#include "lr_skinwad.h"

// ---------------------------------------------------------------------
// Loading skins
// ---------------------------------------------------------------------

// The sounds of Doom's player that a skin can replace (lr_skinwad.h).
static const int skin_sound_sfx[NUM_SKIN_SOUNDS] =
{
    sfx_plpain,             // dsplpain
    sfx_pldeth,             // dspldeth
    sfx_pdiehi,             // dspdiehi
    sfx_oof,                // dsoof
    sfx_noway,              // dsnoway
    sfx_slop,               // dsslop
    sfx_punch,              // dspunch
    sfx_radio,              // dsradio
    sfx_None,               // dsjump (Doom Legacy's own)
    sfx_None,               // dsouch (Doom Legacy's own)
};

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

static char wanted_skin[MAXPLAYERS][SKIN_NAME_LEN];
static int player_skin[MAXPLAYERS];     // index in skins[] + 1, 0: none
static boolean skins_ready;
static int sprite_arrays_size;

// The last lump of this name among the skin's own lumps, else in the rest
// of its file; -1 if none.
static int FindSkinLump(const skin_t *skin, const char *name)
{
    return SkinWad_FindLump(skin->file, skin->first, skin->end, name);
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

    if (index < 0 || index > SHRT_MAX || !SkinWad_IsPatchLump(lump))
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

        memcpy(name, SkinWad_LumpName(skin->file, lump), 8);
        name[8] = '\0';
        M_ForceUppercase(name);

        if (strncmp(name, prefix, 4) || !SkinWad_IsSpriteFrameName(name)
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

    if (!SkinWad_SpriteName(file, skin->first, skin->end, spritename,
                            prefix))
    {
        return;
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
        const int sfx_id = skin_sound_sfx[i];
        const char *lumpname = info->sounds[i];
        sfxinfo_t *sfx;
        int lump;

        if (sfx_id == sfx_None || lumpname[0] == '\0'
         || (lump = FindSkinLump(skin, lumpname)) < 0 || !SkinWad_IsSoundLump(lump))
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

    if ((file = SkinWad_GetFile(skin->path)) == NULL)
    {
        printf("Skins: %s could not be read.\n", skin->path);
        return false;
    }

    if (!SkinWad_FindSkin(file, skin->ordinal, &info, &skin->first,
                          &skin->end))
    {
        return false;
    }

    skin->file = file;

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

static void BuildSkinTranslations(void)
{
    byte map[256];
    int i, color;

    if (SkinWad_DoomColors(map))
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


void R_SetSkinDoomPalette(boolean on)
{
    keep_doom_palette = on;
}

byte *R_SkinTranslation(int lump, int color)
{
    if (!keep_doom_palette || !skins_ready || !SkinWad_IsSkinLump(lump))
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
    SkinWad_Reset();
    skins_ready = false;
    skin_palette_state = 0;
    memset(player_skin, 0, sizeof(player_skin));

    // As with the autoload folders, the shareware game gets no skins.
    if (dir == NULL || gamemode == shareware)
    {
        return;
    }

    SkinWad_ListFolder(dir, AddSkin, NULL);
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

const char *R_PlayerSkinName(int player)
{
    const skin_t *const skin = PlayerSkin(player);

    return skin != NULL ? skin->name : NULL;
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

    return (lump >= 0 && SkinWad_IsPatchLump(lump)) ? lump : -1;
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
