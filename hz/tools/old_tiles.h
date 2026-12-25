#ifndef HZ_OLD_TILES_H
#define HZ_OLD_TILES_H

#include "video_vdp.h"
#include "../src/core/hz_rom.h"
#include "../src/game/game.h"

/* (Session 95) The cartridge's tiles, for the checks alone. Until session
 * 95 the game loaded the tile sheets its pictures were made from and kept a
 * pool of them; it draws the pictures alone now (docs/hackable.md, step 3,
 * piece 7), and what is left of the tiles is here:
 *
 * - the tiles themselves, (session 96) read from the cartridge's image, as
 *   the sheets of them have left assets/: hz_artcheck holds the pictures to
 *   them, and hz_roundtrip packs the pictures back into them (pack_art.h);
 * - the maps' moving tiles, the port's Map_InitAnimTiles, Map_AnimTiles-
 *   Update and Map_AnimTilesUpload, which `make anim` holds to the
 *   cartridge's; the game steps pictures worked out from them (blocks.json);
 * - a frame drawn from tiles, to hold the game's to;
 * - the video memory a game's screen has on the cartridge, for the checks
 *   that start the original's code in the middle of one (make ordermenu).
 *
 * `vram` in all of them is the cartridge's 64 KB, tile n at n * 32. */

#define OLD_TILE        32          /* bytes: 8 x 8 pixels, two a byte */
#define OLD_ANIM_RECORDS 32         /* v_anim_tiles: a map's */
#define OLD_MECH_FRAME  0x200       /* MechFrames: 4 x 4 tiles each */
#define OLD_SPRITES     0x5800      /* SpriteTiles + RadarBlank: tiles
                                       $240-$4FF */
#define OLD_RADAR_BLANK ((0x4C0 - 0x240) * OLD_TILE)    /* in it */
#define OLD_HUD         0x2000      /* HUDTiles: tiles $500-$5FF */
#define OLD_ICON        0x80        /* HUDIcons: 2 x 2 tiles an order */
#define OLD_PHOTO       (1120 * OLD_TILE)   /* a screen: 40 x 28 tiles */
#define OLD_LOGO        (320 * OLD_TILE)    /* 29 x 11, then its palette as
                                               the 320th tile */
#define OLD_TITLE_GFX   (128 * OLD_TILE)    /* tiles $480-$4FF */
#define OLD_BIG_FONT    (256 * OLD_TILE)    /* the menus', the winner's */
#define OLD_STORY_FONT  (80 * OLD_TILE)
#define OLD_ENDE        (64 * OLD_TILE)     /* 16 x 4 */
#define OLD_MAP_BLOCKS  0x4800      /* a pack_map_blocks entry: the blocks'
                                       words, their terrain, and from */
#define OLD_MAP_ANIM    0x4400      /* here on the animated tiles' records */

typedef struct {
    u8  map_tiles[HZ_MAPS][HZ_BLOCKS * OLD_TILE];   /* tiles 0-$1FF */
    u16 map_anim[HZ_MAPS][OLD_ANIM_RECORDS][16];
    u8  map_radar[HZ_MAPS][HZ_RADAR_IMAGE];         /* RadarImages */
    u8  mech[HZ_MECH_FRAMES][OLD_MECH_FRAME];
    u8  sprites[OLD_SPRITES];
    u8  hud[OLD_HUD];
    u8  font[HZ_FONT_TILES * OLD_TILE];             /* tiles $6B1 on */
    u8  icons[HZ_ORDERS][OLD_ICON];
    u8  repair_icon[OLD_ICON];      /* the REPAIR patch's (docs/repair.md) */
    u8  title_photo[OLD_PHOTO];     /* RLE_TankPhotos 0 */
    u8  title_logo[OLD_LOGO];       /* RLE_MenuGfx 2 */
    u8  title_gfx[OLD_TITLE_GFX];   /* RLE_MenuGfx 1: SEGA's logo, the
                                       copyright line */
    u8  menu_font[OLD_BIG_FONT];    /* RLE_MenuGfx 0 */
    u8  winner_font[OLD_BIG_FONT];  /* RLE_WinnerFont */
    u8  winner_photo[OLD_PHOTO];    /* RLE_TankPhotos 1 */
    u8  story_font[OLD_STORY_FONT]; /* RLE_MenuGfx 3 */
    u8  ende[OLD_ENDE];             /* RLE_MenuGfx 4 */
    u8  picture[2][OLD_PHOTO];      /* RLE_EndingPictures: the still life,
                                       the grave */
    u8  forest[OLD_PHOTO];          /* pack_forest */
} OldTiles;

/* The tiles in the cartridge's image `rom` (rom_map.h's addresses, by the
 * disassembly's names); false, having said which, if any isn't there. */
bool old_tiles_from(OldTiles *o, const HzRom *rom);

/* The same from the image the environment's HZ_ROM names; hz.md, the one
 * assembled from the source, when it names none. */
bool old_tiles_load(OldTiles *o);

/* The words of the order menu's frame, 4 a row as assets/art/windows/frame/
 * has its parts (OrderMenu_DrawBorder's; 0: none). */
extern const u16 OLD_FRAME_WORDS[12];

/* An order's icon; order 14's the REPAIR patch's while it is on. */
const u8 *old_order_icon(const OldTiles *o, int order, bool repair);

/* Where art frame `frame` is drawn by its tiles (HzAssets' art_rows' form):
 * the repair truck's by the SUPPLY's, its mechanic's by the INFANTRY's. */
void old_shape(const OldTiles *o, const HzAssets *a, int frame,
               u32 rows[HZ_ART_ROWS]);

/* -- a map's moving tiles -- */

/* What Map_AnimTilesUpdate queued for Map_AnimTilesUpload (v_anim_tile_
 * queue, an entry of $A bytes a record): a copy of tile `from` into the
 * record's own tile, or the record's own picture (v_anim_tile_gfx) put back
 * there. The 68k keeps, for the copy, the DMA's source registers and the
 * VDP command's first word; for the other, the picture's RAM address and
 * the VDP write command. */
typedef struct {
    bool pending;           /* +0: queued this time */
    bool copy;              /* +1: a copy (else the own picture) */
    u16  from;              /* the tile copied */
    u16  to;                /* the slot's VRAM address */
} OldAnimJob;

#define OLD_ANIM_GFX_RAM 0xFF4800u  /* v_anim_tile_gfx */

typedef struct {
    u16 rec[OLD_ANIM_RECORDS][16];          /* v_anim_tiles */
    u8  gfx[OLD_ANIM_RECORDS][OLD_TILE];    /* v_anim_tile_gfx */
    u16 shown[OLD_ANIM_RECORDS];            /* v_anim_tile_shown */
    u8  step[OLD_ANIM_RECORDS];             /* v_anim_tile_step: b7 off */
    OldAnimJob job[OLD_ANIM_RECORDS];       /* v_anim_tile_queue */
    u32 steps;                              /* made since old_anim_init */
} OldAnim;

/* Map n's tiles into `vram` and its records at their start. */
void old_anim_init(OldAnim *a, const OldTiles *o, int map, u8 *vram);

/* The two routines, on a frame whose v_unit_ai_group is `group` (they run
 * on 0's and 6's). */
void old_anim_update(OldAnim *a, u16 group);
void old_anim_upload(OldAnim *a, u16 group, u8 *vram);

/* On to `steps` steps since old_anim_init (Video's block_step). */
void old_anim_run(OldAnim *a, u32 steps, u8 *vram);

/* -- frames from tiles -- */

/* The frame video_compose makes, from the tiles its cells and sprites name
 * in `vram` alone: no picture is looked at. The sprites' colour tables are
 * the repair truck's and its mechanic's. Not the UNITS patch's units
 * behind, nor what is held back under the HUD strip. */
void old_compose(const Video *v, const u8 *vram, u8 out[SCREEN_W * SCREEN_H]);

/* The bytes of a radar buffer (v_radar_buf1/2) holding `pages`; `map` the
 * map being played. */
void old_radar_bytes(const OldTiles *o, const HzRadarPage pages[4], int map,
                     u8 out[HZ_RADAR_IMAGE]);

/* The tiles of the game `g`'s screen put into `cart`'s video memory: the
 * map's as they have moved, the mechs' frames, the sheets, the order menus'
 * icons and radars. Everything but cells and scroll, which are there. */
void old_game_vram(const OldTiles *o, const HzGame *g, VideoVdp *cart);

#endif /* HZ_OLD_TILES_H */
