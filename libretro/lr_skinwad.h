//
// AYCDoom: the WAD files of skins (Doom Legacy's S_SKIN lumps), for all
// of the games: finding the skins of a folder, reading their S_SKIN
// lumps, adding their files to the lump directory, finding their lumps,
// and drawing their graphics in the game's colors. The skins themselves
// are the game's: r_skins.c (Doom), lr_skins.c (Heretic, Hexen, Strife).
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

#ifndef LR_SKINWAD_H
#define LR_SKINWAD_H

#include <stddef.h>

#include "doomtype.h"
#include "lr_game.h"

// The value for the game's own player graphics and sounds.
#define SKINWAD_DEFAULT_NAME "default"

// An S_SKIN lump larger than this is no skin.
#define SKINWAD_MAX_SKIN_LUMP_SIZE 65536

// The sounds that a skin can replace: Doom's player sounds, and Doom
// Legacy's own "dsjump" and "dsouch" (which Doom does not have).
enum
{
    SKIN_SOUND_PLPAIN,
    SKIN_SOUND_PLDETH,
    SKIN_SOUND_PDIEHI,
    SKIN_SOUND_OOF,
    SKIN_SOUND_NOWAY,
    SKIN_SOUND_SLOP,
    SKIN_SOUND_PUNCH,
    SKIN_SOUND_RADIO,
    SKIN_SOUND_JUMP,
    SKIN_SOUND_OUCH,
    NUM_SKIN_SOUNDS
};

// Their keys in S_SKIN lumps: "dsplpain"...
extern const char *const skinwad_sound_keys[NUM_SKIN_SOUNDS];

typedef struct
{
    char name[LR_SKIN_NAME_LEN];    // as given (may be empty)
    char face[4];                   // face prefix (may be empty)
    char sprite[5];                 // sprite name (may be empty)
    boolean other_game;             // "game = heretic"...
    char sounds[NUM_SKIN_SOUNDS][9];
} skininfo_t;

typedef struct
{
    char *path;
    int first;                  // its first lump
    int numlumps;
    char (*names)[8];           // its lump names, hidden in lumpinfo
} skinfile_t;

// Called for each skin found: the value is the skin's name in lower case
// (unique among the skins listed), the label the name as the skin gives
// it, the ordinal which S_SKIN lump of its file it is.
typedef void (*skin_found_t)(const char *value, const char *label,
                             const char *path, int ordinal, void *data);

void SkinWad_ParseSkinLump(const char *text, size_t len, skininfo_t *info);

// Lists the skins of the WAD files of a folder (sorted by file name, then
// in the order of their S_SKIN lumps). Skins of other games, and skins
// with a name already listed, are left out. Returns how many were listed.
int SkinWad_ListFolder(const char *dir, skin_found_t found, void *data);

// The same for the core's options (lr_game_t.ListSkins): needs nothing of
// the game, which has not started yet.
int SkinWad_List(const char *dir, lr_skin_list_cb_t callback, void *data);

// Forgets the files added so far (the game starts again).
void SkinWad_Reset(void);

// The file of a skin, added to the lump directory the first time; NULL if
// it cannot be read.
skinfile_t *SkinWad_GetFile(const char *path);

// The ordinal-th S_SKIN lump of a file, read into info, and the skin's own
// lumps: first to end (excluded), up to the next S_SKIN lump.
boolean SkinWad_FindSkin(const skinfile_t *file, int ordinal,
                         skininfo_t *info, int *first, int *end);

// The hidden name of a lump of a file.
const char *SkinWad_LumpName(const skinfile_t *file, int lump);

// The last lump of this name among the skin's own lumps (first to end),
// else in the rest of its file; -1 if none.
int SkinWad_FindLump(const skinfile_t *file, int first, int end,
                     const char *name);

// The four letters of the skin's sprite: its "sprite" key, else (Doom
// Legacy) those of the lump after its S_SKIN lump. False if none.
boolean SkinWad_SpriteName(const skinfile_t *file, int first, int end,
                           const char *spritekey, char prefix[5]);

boolean SkinWad_IsSkinLumpName(const char *name);
boolean SkinWad_IsMarkerName(const char *name);

// A sprite lump name: 4 characters, a frame and a rotation, and maybe a
// second frame and rotation (drawn flipped).
boolean SkinWad_IsSpriteFrameName(const char *name);

// A graphic in Doom's patch format, with all of its columns in the lump.
boolean SkinWad_IsPatchLump(int lump);

// A sound lump: DMX or WAV.
boolean SkinWad_IsSoundLump(int lump);

// A lump of a skin's file.
boolean SkinWad_IsSkinLump(int lump);

// The colors of Doom's palette in the game's: map[i] is the color of the
// game's palette nearest Doom's color i. True when the game's palette is
// Doom's (map[i] is i for every color).
boolean SkinWad_DoomColors(byte map[256]);

// The same for a game whose players have colors of their own (Heretic,
// Hexen, Strife): Doom's player colors (its green, 112 to 127) on the
// game's player 1 colors, ranges[0] to ranges[1], the darkest on the
// darkest, so that the game's translations give the skin every player's
// color; Doom's other colors on the nearest of the game's palette that is
// in none of the ranges (first and last colors, ending with -1): the
// colors the game's translations change. True when map[i] is i for every
// color.
boolean SkinWad_PlayerColors(byte map[256], const int *ranges);

// map[i] is i, but for the colors of the game's palette from_first to
// from_last, which are on the colors to_first to to_last, the darkest on
// the darkest: a skin in one class's colors drawn in another's.
void SkinWad_RampColors(byte map[256], int from_first, int from_last,
                        int to_first, int to_last);

// Draws a graphic lump of a skin in other colors from now on: each of its
// pixels goes through map (once: a lump done already is left alone).
void SkinWad_RecolorPatch(int lump, const byte map[256]);

#endif
