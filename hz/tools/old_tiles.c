#include "old_tiles.h"

#include "../src/core/hz_lzw.h"
#include "../src/core/hz_rle.h"
#include "../src/extract/rom_map.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* old_tiles.h says what this is for. The moving tiles are the ones the
 * game's anim.c and load.c had until session 95; the tiles are read from
 * the cartridge's image (session 96: from sheets of them in assets/ until
 * then). */

/* -- the cartridge's tiles ------------------------------------------------- */

static bool fail(const char *what, int n)
{
    fprintf(stderr, "old tiles: %s [%d] isn't in the image as it should be\n",
            what, n);
    return false;
}

/* `size` bytes of the image from `addr`. */
static bool raw(const HzRom *rom, const char *what, u32 addr, void *out,
                u32 size)
{
    const u8 *at = hz_rom_at(rom, addr, size);
    if (at == NULL) {
        return fail(what, 0);
    }
    memcpy(out, at, size);
    return true;
}

/* Entry n of the RLE table at `table`, which must unpack to `size` bytes. */
static bool rle(const HzRom *rom, const char *what, u32 table, int n,
                u8 *out, u32 size)
{
    u32 entry;
    u32 got;
    u32 used;
    return (hz_rle_entry(rom->data, rom->size, table, (u32)n, &entry)
            && hz_rle_unpack(rom->data + entry, rom->size - entry, out, size,
                             &got, &used) == HZ_RLE_OK
            && got == size)
        || fail(what, n);
}

/* Entry n of the LZW table at `table`, likewise. */
static bool lzw(const HzRom *rom, const char *what, u32 table, int n,
                u8 *out, u32 size)
{
    u32 src;
    u32 len;
    u32 got;
    return (hz_pack_entry(rom->data, rom->size, table, (u32)n, &src, &len)
            && hz_unpack(rom->data + src, len, out, size, &got)
                   == HZ_UNPACK_OK
            && got == size)
        || fail(what, n);
}

/* The REPAIR patch's icon (docs/repair.md), a hex digit a pixel's colour and
 * '.' none, into its 2 x 2 tiles as HUDIcons has an order's (down each
 * column). */
static void repair_icon(u8 *out)
{
    static const char ROWS[16][17] = {
        "8888888888888888", "8..............8", "8.........88...8",
        "8........88....8", "8........88..8.8", "8........88888.8",
        "8.......88888..8", "8......888.....8", "8.....888......8",
        "8....888.......8", "8...888........8", "8..888.........8",
        "8.888..........8", "8.88...........8", "8..............8",
        "8888888888888888"
    };
    memset(out, 0, OLD_ICON);
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            int v = (ROWS[y][x] == '.') ? 0 : ROWS[y][x] - '0';
            u8 *b = out + ((x >> 3) * 2 + (y >> 3)) * OLD_TILE + (y & 7) * 4
                  + ((x & 7) >> 1);
            *b |= (u8)((x & 1) ? v : v << 4);
        }
    }
}

static bool load_maps(OldTiles *o, const HzRom *rom)
{
    static u8 blocks[OLD_MAP_BLOCKS];
    bool ok = true;
    for (int n = 0; ok && n < HZ_MAPS; n++) {
        ok = lzw(rom, "pack_map_tiles", EXR_pack_map_tiles, n,
                 o->map_tiles[n], sizeof o->map_tiles[n])
          && lzw(rom, "pack_map_blocks", EXR_pack_map_blocks, n, blocks,
                 sizeof blocks)
          && raw(rom, "RadarImages", EXR_RadarImages + (u32)n * HZ_RADAR_IMAGE,
                 o->map_radar[n], HZ_RADAR_IMAGE);
        for (int i = 0; ok && i < OLD_ANIM_RECORDS * 16; i++) {
            o->map_anim[n][i / 16][i % 16] =
                hz_rd16(blocks + OLD_MAP_ANIM + i * 2);
        }
    }
    return ok;
}

bool old_tiles_from(OldTiles *o, const HzRom *rom)
{
    memset(o, 0, sizeof *o);
    repair_icon(o->repair_icon);
    return load_maps(o, rom)
        && raw(rom, "MechFrames", EXR_MechFrames, o->mech, sizeof o->mech)
        && raw(rom, "SpriteTiles", EXR_SpriteTiles, o->sprites,
               sizeof o->sprites)
        && raw(rom, "HUDTiles", EXR_HUDTiles, o->hud, sizeof o->hud)
        && raw(rom, "FontTiles", EXR_FontTiles, o->font, sizeof o->font)
        && raw(rom, "HUDIcons", EXR_HUDIcons, o->icons, sizeof o->icons)
        && rle(rom, "RLE_TankPhotos", EXR_RLE_TankPhotos, 0, o->title_photo,
               sizeof o->title_photo)
        && rle(rom, "RLE_TankPhotos", EXR_RLE_TankPhotos, 1, o->winner_photo,
               sizeof o->winner_photo)
        && rle(rom, "RLE_MenuGfx", EXR_RLE_MenuGfx, 0, o->menu_font,
               sizeof o->menu_font)
        && rle(rom, "RLE_MenuGfx", EXR_RLE_MenuGfx, 1, o->title_gfx,
               sizeof o->title_gfx)
        && rle(rom, "RLE_MenuGfx", EXR_RLE_MenuGfx, 2, o->title_logo,
               sizeof o->title_logo)
        && rle(rom, "RLE_MenuGfx", EXR_RLE_MenuGfx, 3, o->story_font,
               sizeof o->story_font)
        && rle(rom, "RLE_MenuGfx", EXR_RLE_MenuGfx, 4, o->ende,
               sizeof o->ende)
        && rle(rom, "RLE_WinnerFont", EXR_RLE_WinnerFont, 0, o->winner_font,
               sizeof o->winner_font)
        && rle(rom, "RLE_EndingPictures", EXR_RLE_EndingPictures, 0,
               o->picture[0], sizeof o->picture[0])
        && rle(rom, "RLE_EndingPictures", EXR_RLE_EndingPictures, 1,
               o->picture[1], sizeof o->picture[1])
        && lzw(rom, "pack_forest", EXR_pack_forest, 0, o->forest,
               sizeof o->forest);
}

bool old_tiles_load(OldTiles *o)
{
    const char *path = getenv("HZ_ROM");
    HzRom rom;
    if (path == NULL || path[0] == '\0') {
        path = "hz.md";
    }
    if (!hz_rom_load(&rom, path)) {
        fprintf(stderr, "old tiles: %s is not a 512 KB image: the checks draw "
                        "the cartridge's tiles from it (HZ_ROM names another; "
                        "`make rom` makes hz.md)\n", path);
        return false;
    }
    bool ok = old_tiles_from(o, &rom);
    hz_rom_free(&rom);
    return ok;
}

const u16 OLD_FRAME_WORDS[12] = {
    0x25FC, 0x25FD, 0x2DFC, 0x25AC, 0x2DFE, 0,      0x25FE, 0x25AD,
    0x35FC, 0x35FD, 0x3DFC, 0x25AE
};

const u8 *old_order_icon(const OldTiles *o, int order, bool repair)
{
    return (order == ORDER_REPAIR && repair) ? o->repair_icon
                                             : o->icons[order];
}

/* The colour of pixel (x, y) of a tile. */
static u8 tile_px(const u8 *tile, int x, int y)
{
    u8 b = tile[y * 4 + x / 2];
    return (x & 1) ? (u8)(b & 0x0F) : (u8)(b >> 4);
}

void old_shape(const OldTiles *o, const HzAssets *a, int frame,
               u32 rows[HZ_ART_ROWS])
{
    int from = frame;
    if (frame >= HZ_ART_REPAIR && frame < HZ_ART_MECHANIC) {
        from = frame - HZ_ART_REPAIR + HZ_ART_SUPPLY;
    } else if (frame >= HZ_ART_MECHANIC && frame < HZ_ART_BULLET) {
        from = frame - HZ_ART_MECHANIC + HZ_ART_INFANTRY;
    }
    bool mech = frame >= HZ_ART_MECH && frame < HZ_ART_EXPLOSION;
    memset(rows, 0, HZ_ART_ROWS * sizeof rows[0]);
    for (int t = 0; t < (mech ? 16 : HZ_MASK_TILES); t++) {
        int col = t / 4;
        int row = t % 4;
        const u8 *tile = o->mech[mech ? frame - HZ_ART_MECH : 0]
                       + t * OLD_TILE;
        if (!mech) {
            const HzSpriteArt *n = &a->sprite_art[t];
            if (n->frame != from + 1) {
                continue;
            }
            col = n->col;
            row = n->row;
            int number = HZ_MASK_FIRST + t;
            tile = (number < 0x500)
                       ? o->sprites + (number - 0x240) * OLD_TILE
                       : o->hud + (number - 0x500) * OLD_TILE;
        }
        for (int y = 0; y < TILE_H; y++) {
            for (int x = 0; x < TILE_W; x++) {
                if (tile_px(tile, x, y) != 0) {
                    rows[row * TILE_H + y] |= 0x80000000u
                                              >> (col * TILE_W + x);
                }
            }
        }
    }
}

/* -- a map's moving tiles --------------------------------------------------
 *
 * A map has 32 records (v_anim_tiles, the last $400 bytes of its pack_map_
 * blocks entry), 16 words each. Word 0 is a map tile that animates (0: the record is off); words
 * 0, 1, 2 ... are the tiles whose pictures it shows in turn, up to a 0
 * word or the 16th. The picture is put into word 0's own VRAM slot: by a
 * VRAM copy from the tile named, or, when the record comes back to word
 * 0, by a write of the slot's original picture, which Map_InitAnimTiles
 * kept in v_anim_tile_gfx. Records act in order and copy whatever the
 * source slot holds at the time, so one record can show another's
 * animation (VULKAN's records 0-8 copy from $1F0-$1F5, which records 1
 * and 9-14 animate; records 1 and 9 both animate $1F0).
 *
 * Both halves run only when v_unit_ai_group is 0 or 6, as the game's
 * map_animate (src/game/anim.c). */

#define STEP_OFF 0x80           /* v_anim_tile_step: the record is off */

static bool anim_frame(u16 group)
{
    return group == 0 || group == 6;
}

/* A tile's picture in VRAM. The 68k masks the slot to the first 16K (its
 * command's A15-14 are 0). */
static u16 tile_vram(u16 tile)
{
    return (u16)((tile << 5) & 0x3FFF);
}

/* Map_InitAnimTiles ($56D4): each record's first word (low 9 bits) names a
 * map tile; its 32 bytes are kept in v_anim_tile_gfx, so Map_AnimTilesUpdate
 * can put the picture back after copying others over it. Then v_anim_tile_
 * shown = that tile, and v_anim_tile_step 0, or $80 (the record is off)
 * when the tile is 0. */
void old_anim_init(OldAnim *a, const OldTiles *o, int map, u8 *vram)
{
    memset(a, 0, sizeof *a);
    memcpy(vram, o->map_tiles[map], sizeof o->map_tiles[map]);
    memcpy(a->rec, o->map_anim[map], sizeof a->rec);
    for (int r = 0; r < OLD_ANIM_RECORDS; r++) {
        u16 tile = a->rec[r][0] & 0x1FF;
        memcpy(a->gfx[r], vram + tile * OLD_TILE, OLD_TILE);
        a->shown[r] = tile;
        a->step[r] = (tile == 0) ? STEP_OFF : 0;
    }
}

/* Map_AnimTilesUpdate ($5738), from Game_FrameLoop after HUD_UpdateGauges.
 * Each record's job is cleared; an off record does nothing more. Else the
 * word at its step (& $1FF) is the tile to show. If it isn't the one shown,
 * it is now, and a job is queued: the record's own picture back when the
 * tile equals word 0, else a VRAM copy of that tile into word 0's slot.
 * QUIRK: word 0 is compared as a whole word, so a word 0 with bits above
 * $1FF never gets its picture back: it is copied onto itself instead (no
 * record that changes tile has such a word 0). Then the step goes back to 0
 * after 15 or when the next word & $1FF is 0, else on by one. */
void old_anim_update(OldAnim *a, u16 group)
{
    if (!anim_frame(group)) {
        return;
    }
    for (int r = 0; r < OLD_ANIM_RECORDS; r++) {
        OldAnimJob *job = &a->job[r];
        const u16 *rec = a->rec[r];
        job->pending = false;
        job->copy = false;
        u8 step = a->step[r];
        if (step & STEP_OFF) {
            continue;
        }
        /* Steps only ever hold 0-15 (or STEP_OFF); the 68k would read
         * past the record for more. */
        step &= 0x0F;
        u16 tile = (u16)(rec[step] & 0x1FF);
        if (tile != a->shown[r]) {
            a->shown[r] = tile;
            job->pending = true;
            job->copy = tile != rec[0];
            job->from = tile;
            job->to = tile_vram(rec[0]);
        }
        if (step == 15 || (rec[step + 1] & 0x1FF) == 0) {
            a->step[r] = 0;
        } else {
            a->step[r] = (u8)(step + 1);
        }
    }
}

/* Map_AnimTilesUpload ($5812), from Game_FrameLoop after VDP_WaitVBlank, on
 * the same frames: each queued job in order, the record's own picture put
 * back into its tile, or the tile named copied there (on the 68k a VRAM
 * copy DMA of 32 bytes). The rest of it, the colour cycles, is the game's
 * (map_animate). */
void old_anim_upload(OldAnim *a, u16 group, u8 *vram)
{
    if (!anim_frame(group)) {
        return;
    }
    for (int r = 0; r < OLD_ANIM_RECORDS; r++) {
        const OldAnimJob *job = &a->job[r];
        if (!job->pending) {
            continue;
        }
        const u8 *from = job->copy ? vram + tile_vram(job->from) : a->gfx[r];
        memmove(vram + job->to, from, OLD_TILE);
    }
    a->steps++;
}

void old_anim_run(OldAnim *a, u32 steps, u8 *vram)
{
    while (a->steps < steps) {
        old_anim_update(a, 0);
        old_anim_upload(a, 0, vram);
    }
}

/* -- frames from tiles ----------------------------------------------------- */

typedef struct {
    u8   idx;           /* palette entry; 0 colour: nothing drawn */
    bool prio;
} OldPx;

/* Pixel (x, y) of a layer's own 512 x 256. */
static OldPx layer_px(const Video *v, const u8 *vram, LayerId l, int x, int y)
{
    x &= PLANE_COLS * TILE_W - 1;
    y &= PLANE_ROWS * TILE_H - 1;
    Cell c = cell_from_word(v->cells[l][y / TILE_H][x / TILE_W]);
    u8 e = tile_px(vram + c.tile * OLD_TILE,
                   c.flip_h ? 7 - x % TILE_W : x % TILE_W,
                   c.flip_v ? 7 - y % TILE_H : y % TILE_H);
    return (OldPx){ (u8)((e == 0) ? 0 : c.pal * 16 + e), c.prio != 0 };
}

/* The colours the REPAIR patch's truck and its mechanic turn the SUPPLY's
 * and the INFANTRY's into, by a sprite's `colours`. */
static const u8 COLOURS[3][16] = {
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
    { 0, 1, 2, 3, 3, 15, 6, 7, 8, 9, 10, 11, 12, 12, 6, 14 },
    { 0, 1, 2, 3, 4, 5, 6, 2, 12, 9, 10, 11, 12, 13, 14, 15 }
};

static void sprite_px(const Sprite *s, const u8 *vram, int x, int y,
                      OldPx *out)
{
    int w = s->w * TILE_W;
    int h = s->h * TILE_H;
    x -= s->x;
    y -= s->y;
    if (out->idx != 0 || x < 0 || x >= w || y < 0 || y >= h) {
        return;
    }
    x = s->flip_h ? w - 1 - x : x;
    y = s->flip_v ? h - 1 - y : y;
    int tile = (s->tile + x / TILE_W * s->h + y / TILE_H) & 0x7FF;
    u8 e = COLOURS[s->colours % 3][tile_px(vram + tile * OLD_TILE,
                                           x % TILE_W, y % TILE_H)];
    if (e != 0) {
        *out = (OldPx){ (u8)(s->pal * 16 + e), s->prio != 0 };
    }
}

void old_compose(const Video *v, const u8 *vram, u8 out[SCREEN_W * SCREEN_H])
{
    bool menus = v->layout == VIDEO_MENUS;
    Sprite divider;
    memset(&divider, 0, sizeof divider);
    divider.x = VIDEO_DIVIDER_X;
    divider.tile = v->divider_cell.tile;
    divider.w = divider.h = VIDEO_DIVIDER_TILES;
    divider.pal = v->divider_cell.pal;
    divider.prio = 1;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        int x = i % SCREEN_W;
        int y = i / SCREEN_W;
        bool window = menus || y < VIDEO_HUD_LINES
                   || (v->layout == VIDEO_GAME_SPLIT
                       && x >= VIDEO_SPLIT_COLS * TILE_W);
        OldPx a = window ? layer_px(v, vram, LAYER_W, x, y)
                         : layer_px(v, vram, LAYER_A, x + v->scroll_x[LAYER_A],
                                    y + v->scroll_y[LAYER_A]);
        OldPx b = layer_px(v, vram, LAYER_B, x + v->scroll_x[LAYER_B],
                           y + v->scroll_y[LAYER_B]);
        OldPx s = { 0, false };
        if (v->divider && v->layout == VIDEO_GAME_SPLIT
            && y >= VIDEO_HUD_LINES) {
            divider.y = (s16)(y - (y - VIDEO_HUD_LINES)
                                      % (VIDEO_DIVIDER_TILES * TILE_H));
            sprite_px(&divider, vram, x, y, &s);
        }
        for (int k = 0; k < v->sprite_count; k++) {
            sprite_px(&v->sprite[k], vram, x, y, &s);
        }
        /* front to back: sprites, A or the window, B, those in front (the
         * priority bit) before the rest */
        const OldPx order[3] = { s, a, b };
        u8 idx = 0;
        for (int p = 1; p >= 0 && idx == 0; p--) {
            for (int k = 0; k < 3 && idx == 0; k++) {
                if (order[k].idx != 0 && order[k].prio == (p != 0)) {
                    idx = order[k].idx;
                }
            }
        }
        bool drawn = v->display && idx != 0;
        out[i] = drawn ? idx : (u8)(menus ? 0 : 32);    /* the backdrop's */
    }
}

/* -- the video memory of a game's screen ----------------------------------- */

void old_radar_bytes(const OldTiles *o, const HzRadarPage pages[4], int map,
                     u8 out[HZ_RADAR_IMAGE])
{
    memset(out, 0, HZ_RADAR_IMAGE);
    for (int p = 0; p < 4; p++) {
        const HzRadarPage *page = &pages[p];
        const int size = HZ_RADAR_IMAGE / 4;
        u8 *to = out + p * size;
        if (page->picture != NULL) {    /* (else never loaded: 0s) */
            memcpy(to, (page->map ? o->map_radar[map & 7]
                                  : o->sprites + OLD_RADAR_BLANK) + p * size,
                   (size_t)size);
        }
        for (int i = 0; i < VIDEO_DOT_ROWS * VIDEO_DOT_COLS; i++) {
            int r = i / VIDEO_DOT_COLS;
            int c = i % VIDEO_DOT_COLS;
            u8 side = page->dots[r][c];
            if (side == 0) {
                continue;
            }
            u8 *dot = to + (r / 4 * 8 + c / 4) * OLD_TILE + r % 4 * 8 + c % 4;
            dot[0] = dot[4] = (side == 2) ? 0x33 : 0x55;
        }
    }
}

/* Which radar tile (0-63) of which side's buffer VRAM tile `t` is while an
 * order menu keeps its radar there (order_menu.c's RADAR_CELLS); -1: none. */
static int radar_tile(const HzGame *g, int t, int *buffer)
{
    *buffer = 0;
    if (t >= 0x602 && t < 0x680) {          /* split view A's */
        int n = (t - 0x602) % 4;
        return (n < 2) ? (t - 0x602) / 4 * 2 + n : -1;
    }
    *buffer = g->split_screen != 0;
    if (t >= 0x760 && t < 0x780) {
        return t - 0x760;
    }
    if (t >= 0x783 && t < 0x800 && (t - 0x783) % 4 == 0) {
        return 32 + (t - 0x783) / 4;
    }
    return -1;
}

void old_game_vram(const OldTiles *o, const HzGame *g, VideoVdp *cart)
{
    static u8 vram[VDP_VRAM_SIZE];
    static OldAnim anim;
    u8 radar[2][HZ_RADAR_IMAGE];
    const Video *v = g->video;
    memset(vram, 0, sizeof vram);
    old_anim_init(&anim, o, g->map & 7, vram);
    old_anim_run(&anim, v->block_step, vram);
    for (int p = 0; p < 2; p++) {
        memcpy(vram + 0x4000 + p * OLD_MECH_FRAME,
               o->mech[g->mech[p].frame_loaded & (HZ_MECH_FRAMES - 1)],
               OLD_MECH_FRAME);
        old_radar_bytes(o, g->radar_shown[p], g->map, radar[p]);
    }
    memcpy(vram + 0x240 * OLD_TILE, o->sprites, sizeof o->sprites);
    memcpy(vram + 0x500 * OLD_TILE, o->hud, sizeof o->hud);
    memcpy(vram + 0x6B1 * OLD_TILE, o->font, sizeof o->font);
    for (int i = 0; i < v->picture_count; i++) {    /* the orders' icons */
        const VideoPicture *b = &v->pictures[i];
        for (int k = 0; k < HZ_ORDERS; k++) {
            int n = g->assets->icon_art[k];
            if (n != 0
                && b->picture == &g->assets->art_frames[HZ_ART_ICON + n - 1]) {
                memcpy(vram + (b->word & 0x7FF) * OLD_TILE,
                       old_order_icon(o, k, true), OLD_ICON);
            }
        }
    }
    for (int t = 0; t < 0x800; t++) {
        int buffer;
        int n = radar_tile(g, t, &buffer);
        if (n >= 0 && cart->tile[t * OLD_TILE]) {
            memcpy(vram + t * OLD_TILE, radar[buffer] + n * OLD_TILE,
                   OLD_TILE);
        }
    }
    for (u32 i = 0; i < VDP_VRAM_SIZE; i++) {
        if (cart->tile[i] || !video_vdp_cells(cart->vdp, i)) {
            cart->vdp->vram[i] = vram[i];
        }
    }
}
