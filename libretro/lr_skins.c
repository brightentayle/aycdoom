//
// AYCDoom: Doom's skins in Heretic, Hexen and Strife. See lr_skins.h.
//
// The skins are those of the "Player Skin" options: Doom's, in
// <system>/aycdoom/skins/doom-all (lr_skinwad.h). A skin's player sprite
// stands for the player's (in Hexen, for each class's), its frames where
// the game has the like of them (see the frame maps): running, attacking,
// in pain, dying and blown apart. The frames that Doom's player has no
// like of stay the game's own: Hexen's frozen players, burning deaths,
// Heretic's chicken, Hexen's pig...
//
// The skin's graphics are drawn for Doom's palette: once loaded, they
// are recolored to the nearest colors of the game's, but for Doom's player
// colors, which are recolored to the game's player 1 colors (Heretic's
// green, Hexen's blue, Strife's): the game's translations then give the
// skin every player's colors, as they do the game's own player. Its
// sounds stand for the player's pain, death and landing grunts.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lr_skins.h"

#include "i_swap.h"
#include "i_system.h"
#include "m_misc.h"
#include "sounds.h"
#include "w_wad.h"
#include "z_zone.h"

#include "lr_skinwad.h"

#if defined(LR_ENGINE_STRIFE)
#include "d_main.h"
#endif

// The frames a sprite can have (A to ']').
#define MAX_SKIN_FRAMES 29

// The rotations of the game's sprites.
#define NUM_ROTATIONS 8

// ---------------------------------------------------------------------
// The game's player sprites and sounds
// ---------------------------------------------------------------------

// A player sprite of the game, and for each of its frames the frame of
// Doom's player sprite that stands for it (-1: none, the game's own).
// Doom's player: A to D running, E and F attacking, G in pain, H to N
// dying, O to W blown apart.
typedef struct
{
    int sprite;
    const signed char *frames;
    int numframes;
} player_sprite_t;

typedef struct
{
    int key;                    // SKIN_SOUND_*
    int sfx_id;
} skin_sound_t;

#if defined(LR_ENGINE_HERETIC)

// A-D running, E-F attacking, G in pain, H-P dying (two more frames than
// Doom's), Q-Y blown apart.
static const signed char heretic_frames[] =
{
    0, 1, 2, 3, 4, 5, 6,
    7, 8, 9, 10, 11, 12, 13, 13, 13,
    14, 15, 16, 17, 18, 19, 20, 21, 22,
};

static const player_sprite_t player_sprites[] =
{
    { SPR_PLAY, heretic_frames, arrlen(heretic_frames) },
};

static const skin_sound_t skin_sounds[] =
{
    { SKIN_SOUND_PLPAIN, sfx_plrpai },
    { SKIN_SOUND_PLDETH, sfx_plrdth },
    { SKIN_SOUND_PLDETH, sfx_plrwdth },     // the wimpy death
    { SKIN_SOUND_PDIEHI, sfx_plrcdth },     // the crazy death
    { SKIN_SOUND_SLOP,   sfx_gibdth },
    { SKIN_SOUND_OOF,    sfx_plroof },
};

#elif defined(LR_ENGINE_HEXEN)

// The Fighter: Doom's frames, then X frozen.
static const signed char fighter_frames[] =
{
    0, 1, 2, 3, 4, 5, 6,
    7, 8, 9, 10, 11, 12, 13,
    14, 15, 16, 17, 18, 19, 20, 21, 22,
    -1,
};

// The Cleric: A-D running, E-G attacking, H in pain, I-Q dying, R-AA
// blown apart, AB frozen.
static const signed char cleric_frames[] =
{
    0, 1, 2, 3, 4, 5, 4,
    6,
    7, 7, 8, 9, 10, 11, 12, 13, 13,
    14, 15, 16, 17, 18, 19, 20, 21, 22, 22,
    -1,
};

// The Mage: Doom's frames up to P, then R-X blown apart, Y frozen.
static const signed char mage_frames[] =
{
    0, 1, 2, 3, 4, 5, 6,
    7, 8, 9, 10, 11, 12, 13,
    14, 15, 16, 16, 17, 18, 19, 20, 21, 22,
    -1,
};

static const player_sprite_t player_sprites[] =
{
    { SPR_PLAY, fighter_frames, arrlen(fighter_frames) },
    { SPR_CLER, cleric_frames, arrlen(cleric_frames) },
    { SPR_MAGE, mage_frames, arrlen(mage_frames) },
};

static const skin_sound_t skin_sounds[] =
{
    { SKIN_SOUND_PLPAIN, SFX_PLAYER_FIGHTER_PAIN },
    { SKIN_SOUND_PLPAIN, SFX_PLAYER_CLERIC_PAIN },
    { SKIN_SOUND_PLPAIN, SFX_PLAYER_MAGE_PAIN },
    { SKIN_SOUND_PLDETH, SFX_PLAYER_FIGHTER_NORMAL_DEATH },
    { SKIN_SOUND_PLDETH, SFX_PLAYER_CLERIC_NORMAL_DEATH },
    { SKIN_SOUND_PLDETH, SFX_PLAYER_MAGE_NORMAL_DEATH },
    { SKIN_SOUND_PDIEHI, SFX_PLAYER_FIGHTER_CRAZY_DEATH },
    { SKIN_SOUND_PDIEHI, SFX_PLAYER_CLERIC_CRAZY_DEATH },
    { SKIN_SOUND_PDIEHI, SFX_PLAYER_MAGE_CRAZY_DEATH },
    { SKIN_SOUND_SLOP,   SFX_PLAYER_FIGHTER_EXTREME1_DEATH },
    { SKIN_SOUND_SLOP,   SFX_PLAYER_FIGHTER_EXTREME2_DEATH },
    { SKIN_SOUND_SLOP,   SFX_PLAYER_FIGHTER_EXTREME3_DEATH },
    { SKIN_SOUND_SLOP,   SFX_PLAYER_CLERIC_EXTREME1_DEATH },
    { SKIN_SOUND_SLOP,   SFX_PLAYER_CLERIC_EXTREME2_DEATH },
    { SKIN_SOUND_SLOP,   SFX_PLAYER_CLERIC_EXTREME3_DEATH },
    { SKIN_SOUND_SLOP,   SFX_PLAYER_MAGE_EXTREME1_DEATH },
    { SKIN_SOUND_SLOP,   SFX_PLAYER_MAGE_EXTREME2_DEATH },
    { SKIN_SOUND_SLOP,   SFX_PLAYER_MAGE_EXTREME3_DEATH },
    { SKIN_SOUND_OOF,    SFX_PLAYER_FIGHTER_GRUNT },
    { SKIN_SOUND_OOF,    SFX_PLAYER_CLERIC_GRUNT },
    { SKIN_SOUND_OOF,    SFX_PLAYER_MAGE_GRUNT },
    { SKIN_SOUND_NOWAY,  SFX_PLAYER_FIGHTER_FAILED_USE },
    { SKIN_SOUND_NOWAY,  SFX_PLAYER_CLERIC_FAILED_USE },
    { SKIN_SOUND_NOWAY,  SFX_PLAYER_MAGE_FAILED_USE },
};

#else // Strife

// A-D running, E-F attacking, G-P dying (three more frames than Doom's),
// Q in pain. Strife's player is blown apart in a sprite of its own.
static const signed char strife_frames[] =
{
    0, 1, 2, 3, 4, 5,
    7, 8, 9, 10, 11, 12, 13, 13, 13, 13,
    6,
};

static const player_sprite_t player_sprites[] =
{
    { SPR_PLAY, strife_frames, arrlen(strife_frames) },
};

static const skin_sound_t skin_sounds[] =
{
    { SKIN_SOUND_PLPAIN, sfx_plpain },
    { SKIN_SOUND_PLDETH, sfx_pldeth },
    { SKIN_SOUND_PDIEHI, sfx_plxdth },
    { SKIN_SOUND_SLOP,   sfx_slop },
    { SKIN_SOUND_OOF,    sfx_oof },
    { SKIN_SOUND_NOWAY,  sfx_noway },
};

#endif

#define NUM_PLAYER_SPRITES arrlen(player_sprites)
#define MAX_SKIN_SOUNDS arrlen(skin_sounds)

// ---------------------------------------------------------------------
// Skins
// ---------------------------------------------------------------------

typedef struct
{
    char name[LR_SKIN_NAME_LEN];    // lower case
    char *path;
    int ordinal;                    // which S_SKIN lump of the file

    int state;                      // 0: not loaded, 1: loaded, -1: failed
    skinfile_t *file;
    int first, end;                 // the skin's own lumps

    // The skin's frames by letter, as Doom's player has them.
    spriteframe_t frames[MAX_SKIN_FRAMES];
    boolean usable[MAX_SKIN_FRAMES];

    // The game's player sprites with the skin's frames (numframes 0:
    // none of them).
    spritedef_t sprites[NUM_PLAYER_SPRITES];

    int numsounds;
    int sound_ids[MAX_SKIN_SOUNDS];
    sfxinfo_t sounds[MAX_SKIN_SOUNDS];
} skin_t;

static skin_t *skins;
static int numskins;

static char wanted_skin[MAXPLAYERS][LR_SKIN_NAME_LEN];
static int player_skin[MAXPLAYERS];     // index in skins[] + 1, 0: none
static boolean skins_ready;
static int sprite_arrays_size;

// Doom's colors in the game's palette.
static byte doom_colors[256];
static boolean doom_palette;            // the game's palette is Doom's

// The colors of the game's players that its translations change: player
// 1's first, on which Doom's player colors go (SkinWad_PlayerColors()).
#if defined(LR_ENGINE_HERETIC)
static const int player_colors[] = { 225, 240, -1 };
#elif defined(LR_ENGINE_HEXEN)
// The Cleric's and the Mage's (blue for player 1), then the Fighter's
// (gold for player 1). A skin has the Cleric's and Mage's colors in every
// class (r_things.c), but on the class screen (R_SkinClassColors()).
static const int player_colors[] = { 146, 163, 246, 254, -1 };
static byte fighter_colors[256];
#elif defined(LR_ENGINE_STRIFE)
static const int player_colors[] = { 128, 143, -1 };
#endif

static void GrowSpriteArray(fixed_t **array, int oldsize, int newsize)
{
    fixed_t *grown = Z_Malloc(newsize * sizeof(fixed_t), PU_STATIC, NULL);

    memcpy(grown, *array, oldsize * sizeof(fixed_t));
    memset(grown + oldsize, 0, (newsize - oldsize) * sizeof(fixed_t));
    Z_Free(*array);
    *array = grown;
}

// Gives a skin's sprite lump the sizes that R_InitSpriteLumps() gives the
// game's sprites, and the game's colors. Sprite frames keep lump numbers
// relative to the first sprite lump as shorts, which must reach the lump.
static boolean SetUpSpriteLump(int lump)
{
    const int index = lump - firstspritelump;
    const patch_t *patch;

    if (index < 0 || index > SHRT_MAX || !SkinWad_IsPatchLump(lump))
    {
        return false;
    }

    if (!doom_palette)
    {
        SkinWad_RecolorPatch(lump, doom_colors);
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

// R_InstallSpriteLump() of r_things.c, leaving out what does not fit: the
// game's sprites have 8 rotations. state: -1 none yet, 0 one for all
// rotations, 1 one for each.
static void InstallSkinLump(skin_t *skin, int *state, int *maxframe,
                            int lump, int frame, int rot, boolean flipped)
{
    spriteframe_t *dest = &skin->frames[frame];
    const int rotation = (rot >= 'A') ? rot - 'A' + 10 : rot - '0';
    int r;

    if (rotation > NUM_ROTATIONS)
    {
        return;
    }

    if (frame > *maxframe)
    {
        *maxframe = frame;
    }

    if (rotation == 0)
    {
        for (r = 0; r < NUM_ROTATIONS; r++)
        {
            if (dest->lump[r] == -1)
            {
                dest->lump[r] = lump - firstspritelump;
                dest->flip[r] = (byte) flipped;
            }
        }

        if (state[frame] < 0)
        {
            state[frame] = 0;
        }
        return;
    }

    if (dest->lump[rotation - 1] != -1)
    {
        return;
    }

    dest->lump[rotation - 1] = lump - firstspritelump;
    dest->flip[rotation - 1] = (byte) flipped;
    state[frame] = 1;
}

static boolean AddSkinFrames(skin_t *skin, const char *prefix, int from,
                             int to, int *state, int *maxframe)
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

        InstallSkinLump(skin, state, maxframe, lump, name[4] - 'A', name[5],
                        false);

        if (name[6])
        {
            InstallSkinLump(skin, state, maxframe, lump, name[6] - 'A',
                            name[7], true);
        }

        found = true;
    }

    return found;
}

// The skin's frames, and the game's player sprites with them. A frame that
// the skin lacks (or has without all of its rotations) is the game's own.
static void BuildSkinSprites(skin_t *skin, const char *spritekey)
{
    const skinfile_t *file = skin->file;
    int state[MAX_SKIN_FRAMES];
    char prefix[5];
    int maxframe = -1;
    int frame;
    size_t i;

    memset(skin->frames, -1, sizeof(skin->frames));
    memset(skin->usable, 0, sizeof(skin->usable));

    for (frame = 0; frame < MAX_SKIN_FRAMES; frame++)
    {
        state[frame] = -1;
    }

    if (!SkinWad_SpriteName(file, skin->first, skin->end, spritekey, prefix))
    {
        return;
    }

    if (!AddSkinFrames(skin, prefix, skin->first, skin->end, state,
                       &maxframe))
    {
        AddSkinFrames(skin, prefix, file->first,
                      file->first + file->numlumps, state, &maxframe);
    }

    for (frame = 0; frame <= maxframe; frame++)
    {
        int r;

        if (state[frame] == 1)
        {
            for (r = 0; r < NUM_ROTATIONS; r++)
            {
                if (skin->frames[frame].lump[r] == -1)
                {
                    state[frame] = -1;
                    break;
                }
            }
        }

        skin->frames[frame].rotate = (state[frame] == 1);
        skin->usable[frame] = (state[frame] >= 0);
    }

    for (i = 0; i < NUM_PLAYER_SPRITES; i++)
    {
        const player_sprite_t *ps = &player_sprites[i];
        const spritedef_t *def = &sprites[ps->sprite];
        spritedef_t *dest = &skin->sprites[i];
        boolean any = false;

        dest->numframes = 0;

        if (def->numframes <= 0)
        {
            continue;
        }

        dest->spriteframes = Z_Malloc(def->numframes * sizeof(spriteframe_t),
                                      PU_STATIC, NULL);

        for (frame = 0; frame < def->numframes; frame++)
        {
            const int from = frame < ps->numframes ? ps->frames[frame] : -1;

            if (from >= 0 && from <= maxframe && skin->usable[from])
            {
                dest->spriteframes[frame] = skin->frames[from];
                any = true;
            }
            else
            {
                dest->spriteframes[frame] = def->spriteframes[frame];
            }
        }

        if (any)
        {
            dest->numframes = def->numframes;
        }
        else
        {
            Z_Free(dest->spriteframes);
            dest->spriteframes = NULL;
        }
    }
}

static void LoadSkinSounds(skin_t *skin, const skininfo_t *info)
{
    size_t i;

    skin->numsounds = 0;

    for (i = 0; i < MAX_SKIN_SOUNDS; i++)
    {
        const char *lumpname = info->sounds[skin_sounds[i].key];
        sfxinfo_t *sfx;
        int lump;

        if (lumpname[0] == '\0'
         || (lump = SkinWad_FindLump(skin->file, skin->first, skin->end,
                                     lumpname)) < 0
         || !SkinWad_IsSoundLump(lump))
        {
            continue;
        }

        sfx = &skin->sounds[skin->numsounds];
        *sfx = S_sfx[skin_sounds[i].sfx_id];
        sfx->link = NULL;
        sfx->lumpnum = lump;
        sfx->usefulness = 0;
        sfx->driver_data = NULL;
        M_StringCopy(sfx->name, strncasecmp(lumpname, "DS", 2) ? lumpname
                                                                : lumpname + 2,
                     sizeof(sfx->name));
        skin->sound_ids[skin->numsounds++] = skin_sounds[i].sfx_id;
    }
}

static boolean LoadSkin(skin_t *skin)
{
    skinfile_t *file;
    skininfo_t info;
    size_t i;
    int numsprites = 0;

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
    BuildSkinSprites(skin, info.sprite);
    LoadSkinSounds(skin, &info);

    for (i = 0; i < NUM_PLAYER_SPRITES; i++)
    {
        numsprites += skin->sprites[i].numframes > 0;
    }

    printf("Skins: \"%s\" from %s: %s sprites, %d sounds.\n",
           skin->name, M_BaseName(skin->path), numsprites ? "with" : "no",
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

static const skin_t *PlayerSkin(int player)
{
    if (player < 0 || player >= MAXPLAYERS || player_skin[player] == 0)
    {
        return NULL;
    }

    return &skins[player_skin[player] - 1];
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
    memset(player_skin, 0, sizeof(player_skin));

    // As in Doom, the shareware games (and Strife's demo) get no skins.
#if defined(LR_ENGINE_STRIFE)
    if (isdemoversion)
    {
        return;
    }
#else
    if (gamemode == shareware)
    {
        return;
    }
#endif

    if (dir == NULL)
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
    doom_palette = SkinWad_PlayerColors(doom_colors, player_colors);
#if defined(LR_ENGINE_HEXEN)
    SkinWad_RampColors(fighter_colors, player_colors[0], player_colors[1],
                       player_colors[2], player_colors[3]);
#endif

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

// The player a thing is drawn for.
static const player_t *ThingPlayer(const mobj_t *thing)
{
#if defined(LR_ENGINE_HEXEN)
    // The shadows that the Boots of Speed leave behind
    if (thing->player == NULL && thing->type == MT_PLAYER_SPEED
     && thing->target != NULL)
    {
        return thing->target->player;
    }
#endif

    return thing->player;
}

#if defined(LR_ENGINE_HEXEN)
int R_SkinPlayer(const mobj_t *thing)
{
    const player_t *const player = ThingPlayer(thing);

    return player != NULL ? player - players : -1;
}
#endif

spritedef_t *R_ThingSprites(const mobj_t *thing)
{
    const player_t *const player = ThingPlayer(thing);
    const skin_t *skin;
    size_t i;

    if (player != NULL && (skin = PlayerSkin(player - players)) != NULL)
    {
        for (i = 0; i < NUM_PLAYER_SPRITES; i++)
        {
            if (thing->sprite == player_sprites[i].sprite
             && (thing->frame & FF_FRAMEMASK) < skin->sprites[i].numframes)
            {
                return (spritedef_t *) &skin->sprites[i];
            }
        }
    }

    return &sprites[thing->sprite];
}

#if defined(LR_ENGINE_HEXEN)
byte *R_SkinClassColors(int pclass)
{
    // The Fighter's gold; the Mage's red, as its graphics have it there
    // (the translation of its player 2); the Cleric's maroon (that of
    // player 15, made by the core: see R_InitTranslationTables)
    if (pclass == PCLASS_FIGHTER)
    {
        return fighter_colors;
    }

    if (pclass == PCLASS_CLERIC)
    {
        return translationtables + (pclass * NUMTRANSLATIONS + 13) * 256;
    }

    return translationtables + pclass * NUMTRANSLATIONS * 256;
}
#endif

patch_t *R_SkinFrontPatch(int player, int frame, boolean *flipped)
{
    const skin_t *skin = PlayerSkin(player);

    if (skin == NULL || frame < 0 || frame >= MAX_SKIN_FRAMES
     || !skin->usable[frame])
    {
        return NULL;
    }

    *flipped = skin->frames[frame].flip[0] != 0;

    return W_CacheLumpNum(skin->frames[frame].lump[0] + firstspritelump,
                          PU_CACHE);
}

sfxinfo_t *R_SkinSound(const void *origin, int sound_id)
{
    skin_t *skin;
    int player;
    int i;

    // The skins' sounds are digital ones.
    if (origin == NULL || snd_sfxdevice == SNDDEVICE_PCSPEAKER)
    {
        return NULL;
    }

    for (player = 0; player < MAXPLAYERS; player++)
    {
        if (playeringame[player] && origin == players[player].mo)
        {
            break;
        }
    }

    if ((skin = (skin_t *) PlayerSkin(player)) == NULL)
    {
        return NULL;
    }

    for (i = 0; i < skin->numsounds; i++)
    {
        if (skin->sound_ids[i] == sound_id)
        {
            return &skin->sounds[i];
        }
    }

    return NULL;
}
