#ifndef HZ_PACK_ART_H
#define HZ_PACK_ART_H

#include "old_tiles.h"

/* (Session 96) The cartridge's art packed back from the pictures the game
 * draws (assets/art/, and each map's blocks.png and anim.png), for `make
 * roundtrip`: the extractors the other way round. Each picture is read with
 * what says how the cartridge puts the same thing on the screen -- a map's
 * block words, the HUD strip's, a sprite's tiles down each column -- so each
 * 8 x 8 piece of it is a tile of a block of art, mirrored or not, and says
 * what that tile's pixels are. A tile shown in several pictures has to be
 * the same in all of them.
 *
 * What a pixel says is its colour's place in the palette line the picture
 * was made with (which has to be the cartridge's): the one its mask names,
 * else the places that hold the colour it is painted in. Where the line has
 * a colour twice and no mask tells which, it is one of the two; the
 * cartridge's has to be among them.
 *
 * What no picture gives is written down in pack_art.c (LEFT_OUT), and
 * anything else left out is a fault: tiles nothing draws. */

#define PACK_BLOCKS_MAX 48
#define PACK_NAME       40

typedef struct {
    char name[PACK_NAME];       /* the disassembly's, [its entry] */
    u32  addr;                  /* the block's, or its table's */
    const u8 *want;             /* the cartridge's tiles, unpacked */
    u8  *packed;                /* the same from the pictures; a tile none
                                   shows is the cartridge's own */
    int  tiles;
    int  blank;                 /* tiles no picture shows, nothing in them */
    int  unshown;               /* tiles no picture shows, and yet drawn on */
    int  alike;                 /* pixels one of two entries of one colour */
} PackBlock;

typedef struct {
    PackBlock block[PACK_BLOCKS_MAX];
    int blocks;
    int pictures;               /* read */
    int faults;                 /* said on stdout */
} PackArt;

/* Packs every block of art; `o` the cartridge's own (old_tiles_from), `rom`
 * the image, for its palettes. False when out of memory. */
bool pack_art(PackArt *pack, const HzAssets *a, const OldTiles *o,
              const HzRom *rom);
void pack_art_free(PackArt *pack);

#endif /* HZ_PACK_ART_H */
