#include "pack_art.h"

#include "../src/extract/rom_map.h"
#include "../src/game/tables.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* pack_art.h says what this is for. */

#define PIXELS 64                       /* a tile's */
#define ANY    0xFFFF                   /* a pixel not known: any of the 16 */
#define SAID   20                       /* faults said in full */

/* The steps a map's moving tiles are followed for. */
#define MOVES_FOLLOWED (4 * ANIM_STEPS_MAX)

/* What the pictures leave out, by block of art: tiles none shows, blank and
 * drawn on, and pixels that are one of two entries of one colour (pack_art.h).
 * SpriteTiles' are the 32 before FWA's; HUDIcons' the icons of the 8 orders
 * that have none; a map's the tiles no block of its own places and no
 * record moves into one. The photos', ENDE's and WINNER's palettes hold a
 * colour twice. */
static const struct {
    const char *name;
    int blank, unshown, alike;
} LEFT_OUT[] = {
    { "SpriteTiles", 32, 0, 0 },
    { "HUDTiles", 8, 0, 0 },
    { "HUDIcons", 32, 0, 0 },
    { "RLE_TankPhotos [0]", 0, 0, 12572 },
    { "RLE_TankPhotos [1]", 0, 0, 5201 },
    { "RLE_MenuGfx [4]", 0, 0, 729 },
    { "RLE_WinnerFont [0]", 0, 0, 1268 },
    { "pack_map_tiles [0]", 77, 55, 0 },
    { "pack_map_tiles [1]", 51, 50, 0 },
    { "pack_map_tiles [2]", 67, 36, 0 },
    { "pack_map_tiles [3]", 165, 24, 0 },
    { "pack_map_tiles [4]", 77, 51, 0 },
    { "pack_map_tiles [5]", 56, 37, 0 },
    { "pack_map_tiles [6]", 102, 37, 0 },
    { "pack_map_tiles [7]", 93, 77, 0 },
};

/* A block being packed: what each pixel of its tiles can be (bit n: entry n
 * of its palette line), ANY until a picture shows the tile. */
typedef struct {
    PackBlock *to;
    u16 *can;                           /* tiles * PIXELS */
    u8  *shown;                         /* a tile: a picture has it */
} Block;

static PackArt *g_pack;
static Block    g_blocks[PACK_BLOCKS_MAX];

/* The picture being read. */
static struct {
    const Picture *p;
    char  name[64];
    u16   named;                        /* the colours its masks name */
    u8   *covered;                      /* a pixel: a tile's */
    bool  told;                         /* a fault of it is said already */
} g_pic;

static void fault(const char *fmt, ...)
{
    if (g_pack->faults++ < SAID) {
        va_list ap;
        va_start(ap, fmt);
        printf("  ");
        vprintf(fmt, ap);
        printf("\n");
        va_end(ap);
    }
}

/* -- blocks of art --------------------------------------------------------- */

static Block *block(const char *name, int entry, u32 addr, const u8 *want,
                    int tiles)
{
    PackBlock *to = &g_pack->block[g_pack->blocks];
    Block *b = &g_blocks[g_pack->blocks];
    memset(to, 0, sizeof *to);
    if (entry < 0) {
        snprintf(to->name, sizeof to->name, "%s", name);
    } else {
        snprintf(to->name, sizeof to->name, "%s [%d]", name, entry);
    }
    to->addr = addr;
    to->want = want;
    to->tiles = tiles;
    to->packed = calloc((size_t)tiles, OLD_TILE);
    b->to = to;
    b->can = malloc((size_t)tiles * PIXELS * sizeof *b->can);
    b->shown = calloc((size_t)tiles, 1);
    g_pack->blocks++;
    if (to->packed == NULL || b->can == NULL || b->shown == NULL) {
        return NULL;
    }
    for (int i = 0; i < tiles * PIXELS; i++) {
        b->can[i] = ANY;
    }
    return b;
}

static int want_px(const PackBlock *b, int tile, int i)
{
    u8 two = b->want[tile * OLD_TILE + i / 2];
    return (i & 1) ? two & 15 : two >> 4;
}

/* The block's tiles from what its pixels can be. */
static void finish(Block *b)
{
    PackBlock *to = b->to;
    for (int t = 0; t < to->tiles; t++) {
        bool drawn = false;
        for (int i = 0; i < PIXELS; i++) {
            int want = want_px(to, t, i);
            u16 can = b->can[t * PIXELS + i];
            int is = want;
            if (b->shown[t]) {
                to->alike += (can & (can - 1)) != 0;
                for (is = 0; is < 15 && ((can >> is) & 1) == 0; is++) {
                }
                is = ((can >> want) & 1) ? want : is;
            }
            drawn = drawn || want != 0;
            to->packed[t * OLD_TILE + i / 2] |= (u8)((i & 1) ? is : is << 4);
        }
        to->blank += !b->shown[t] && !drawn;
        to->unshown += !b->shown[t] && drawn;
    }
}

/* What frame f of HzAssets.art_frames is, for a fault: its thing in
 * assets/art/ and which of its frames, in its JSON's order. */
static void frame_name(int f, char *out, size_t n)
{
    static const struct {
        int first;
        const char *thing;
    } THINGS[] = {
        { 0, "units/amr_51d" }, { 5, "units/tax_52" }, { 10, "units/sam_42" },
        { 15, "units/st_57u" }, { HZ_ART_SUPPLY, "units/supply" },
        { 25, "units/grm_34a" }, { 30, "units/tax_52_turret" },
        { 35, "units/st_57u_turret" }, { 40, "units/fwa" },
        { HZ_ART_INFANTRY, "units/infantry" }, { HZ_ART_MECH, "sprites/mech" },
        { HZ_ART_EXPLOSION, "sprites/explosion" },
        { HZ_ART_SHADOW, "sprites/jet_shadow" },
        { HZ_ART_REPAIR, "units/repair" }, { HZ_ART_MECHANIC, "units/mechanic" },
        { HZ_ART_BULLET, "sprites/bullet" },
        { HZ_ART_MISSILE, "sprites/missile" },
        { HZ_ART_BURST, "sprites/shot_burst" },
        { HZ_ART_SUPPLIES, "sprites/out_of_supplies" },
        { HZ_ART_BAR, "sprites/outpost_bar" }, { HZ_ART_ALERT, "sprites/alert" },
        { HZ_ART_ARROW, "sprites/missile_arrow" },
        { HZ_ART_RADARMECH, "sprites/radar_mech" },
        { HZ_ART_RADARPOST, "sprites/radar_post" },
        { HZ_ART_MENUUNIT, "menu/unit_picture" },
        { HZ_ART_ICON, "menu/order_icon" },
        { HZ_ART_DIVIDER, "sprites/divider" },
    };
    size_t k = sizeof THINGS / sizeof THINGS[0] - 1;
    while (k > 0 && THINGS[k].first > f) {
        k--;
    }
    snprintf(out, n, "art/%s, frame %d (from 0)", THINGS[k].thing,
             f - THINGS[k].first);
}

/* -- pictures -------------------------------------------------------------- */

/* Pixel i of the picture as the entries it can be (bit 0: nothing drawn). */
static u16 says(int i)
{
    const Picture *p = g_pic.p;
    const u8 *q = p->rgba + (size_t)i * 4;
    int mask = (p->team != NULL) ? p->team[i] : 0;
    if (mask == 0 && p->slots != NULL) {
        mask = p->slots[i];
    }
    if (q[3] == 0) {
        return (mask == 0) ? 1 : 0;
    }
    u16 can = 0;
    for (int e = 1; e < 16; e++) {
        const Rgb8 *c = &p->palette[e];
        if (c->r == q[0] && c->g == q[1] && c->b == q[2]) {
            can |= (u16)(1u << e);
        }
    }
    return (mask != 0) ? (u16)(can & (1u << mask))
                       : (u16)(can & ~(unsigned)g_pic.named);
}

/* Picture `p` from here on, made with the 16 colours at `line`. */
static bool picture(const Picture *p, const u16 *line, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_pic.name, sizeof g_pic.name, fmt, ap);
    va_end(ap);
    size_t count = (size_t)p->w * (size_t)p->h;
    free(g_pic.covered);
    g_pic.covered = calloc(count + 1, 1);
    g_pic.p = p;
    g_pic.told = false;
    if (g_pic.covered == NULL) {
        return false;
    }
    g_pack->pictures++;
    g_pic.named = p->team_colours;
    for (size_t i = 0; i < count; i++) {
        g_pic.named |= (u16)((p->team != NULL ? 1u << p->team[i] : 0)
                             | (p->slots != NULL ? 1u << p->slots[i] : 0));
    }
    g_pic.named &= 0xFFFE;
    for (int e = 0; e < 16; e++) {
        const Rgb8 c = cram_to_rgb8(line[e]);
        if (memcmp(&c, &p->palette[e], sizeof c) != 0) {
            fault("%s: colour %d of its palette isn't the cartridge's",
                  g_pic.name, e);
            break;
        }
    }
    return true;
}

/* The picture's 8 x 8 pixels at (px, py) are tile `tile` of block `b`,
 * mirrored as asked. */
static void is_tile(Block *b, int tile, int px, int py, bool flip_h,
                    bool flip_v)
{
    const Picture *p = g_pic.p;
    if (tile < 0 || tile >= b->to->tiles || px < 0 || py < 0
        || px + TILE_W > p->w || py + TILE_H > p->h) {
        fault("%s: %s has no tile %d, or it is off the picture", g_pic.name,
              b->to->name, tile);
        return;
    }
    b->shown[tile] = 1;
    for (int i = 0; i < PIXELS; i++) {
        int x = flip_h ? 7 - i % 8 : i % 8;
        int y = flip_v ? 7 - i / 8 : i / 8;
        int at = (py + y) * p->w + px + x;
        u16 *can = &b->can[tile * PIXELS + i];
        u16 both = (u16)(*can & says(at));
        g_pic.covered[at] = 1;
        if (both == 0) {
            if (!g_pic.told) {
                fault("%s: at (%d, %d), %s tile %d: %s", g_pic.name, px + x,
                      py + y, b->to->name, tile,
                      (says(at) == 0) ? "a colour or a mask that isn't its "
                                        "palette's"
                                      : "not as another picture has it");
            }
            g_pic.told = true;
            both = says(at);            /* this picture's, then */
        }
        *can = both;
    }
}

/* The picture is read: nothing of it is drawn but its tiles. */
static void picture_end(void)
{
    const Picture *p = g_pic.p;
    for (int i = 0; i < p->w * p->h; i++) {
        if (!g_pic.covered[i] && says(i) != 1) {
            fault("%s: (%d, %d) is drawn, or masked, where no tile is",
                  g_pic.name, i % p->w, i / p->w);
            return;
        }
    }
}

/* A picture of `count` tiles in reading order from tile `first`. */
static bool in_order(const Picture *p, const u16 *line, Block *b, int first,
                     int count, const char *name)
{
    if (!picture(p, line, "%s", name)) {
        return false;
    }
    for (int k = 0; k < count; k++) {
        int across = p->w / TILE_W;
        is_tile(b, first + k, k % across * TILE_W, k / across * TILE_H, false,
                false);
    }
    picture_end();
    return true;
}

/* A picture whose cells are these words' tiles (0: none), tile $500 on. */
static bool by_words(const Picture *p, const u16 *line, Block *hud,
                     const u16 *words, int count, const char *name)
{
    if (!picture(p, line, "%s", name)) {
        return false;
    }
    for (int k = 0; k < count; k++) {
        int across = p->w / TILE_W;
        if (words[k] != 0) {
            is_tile(hud, (words[k] & 0x7FF) - 0x500, k % across * TILE_W,
                    k / across * TILE_H, (words[k] & 0x0800) != 0,
                    (words[k] & 0x1000) != 0);
        }
    }
    picture_end();
    return true;
}

static void line_at(const HzRom *rom, u32 addr, u16 line[16])
{
    for (u32 i = 0; i < 16; i++) {
        line[i] = hz_rd16(rom->data + addr + i * 2);
    }
}

/* -- the game's sprites, the HUD and the order menu ------------------------ */

static bool sprites(const HzAssets *a, const OldTiles *o, const HzRom *rom)
{
    u16 line1[16];
    u16 line2[16];
    u16 cycling[16] = { 0 };            /* line 0, as ColourCycles has it */
    line_at(rom, EXR_GamePalettes, line1);
    line_at(rom, EXR_GamePalettes + 32, line2);
    cycling[2] = hz_rd16(rom->data + EXR_ColourCycles);
    cycling[11] = hz_rd16(rom->data + EXR_ColourCycles + 32);

    Block *mech = block("MechFrames", -1, EXR_MechFrames, &o->mech[0][0],
                        (int)sizeof o->mech / OLD_TILE);
    Block *sprite = block("SpriteTiles", -1, EXR_SpriteTiles, o->sprites,
                          OLD_SPRITES / OLD_TILE);
    Block *hud = block("HUDTiles", -1, EXR_HUDTiles, o->hud,
                       OLD_HUD / OLD_TILE);
    Block *icons = block("HUDIcons", -1, EXR_HUDIcons, &o->icons[0][0],
                         (int)sizeof o->icons / OLD_TILE);
    Block *font = block("FontTiles", -1, EXR_FontTiles, o->font,
                        HZ_FONT_TILES);
    if (mech == NULL || sprite == NULL || hud == NULL || icons == NULL
        || font == NULL) {
        return false;
    }

    for (int f = 0; f < HZ_ART_FRAMES; f++) {
        const Picture *p = &a->art_frames[f];
        int icon = f - HZ_ART_ICON;
        bool ours = (f >= HZ_ART_REPAIR && f < HZ_ART_BULLET)
                 || (icon >= 0 && icon < HZ_ART_ICONS
                     && a->icon_art[ORDER_REPAIR] == icon + 1);
        if (ours) {
            continue;                   /* the REPAIR patch's */
        }
        bool side = p->team != NULL;
        char name[64];
        frame_name(f, name, sizeof name);
        if (!picture(p, side ? line2 : (p->slots != NULL) ? cycling : line1,
                     "%s", name)) {
            return false;
        }
        int tiles = 0;
        if (f >= HZ_ART_MECH && f < HZ_ART_EXPLOSION) {
            for (int k = 0; k < 16; k++, tiles++) {
                is_tile(mech, (f - HZ_ART_MECH) * 16 + k, k / 4 * TILE_W,
                        k % 4 * TILE_H, false, false);
            }
        }
        for (int n = 0; n < HZ_ORDERS; n++) {
            for (int k = 0; k < 4 && icon >= 0 && a->icon_art[n] == icon + 1;
                 k++, tiles++) {
                is_tile(icons, n * 4 + k, k / 2 * TILE_W, k % 2 * TILE_H,
                        false, false);
            }
        }
        for (int t = 0; t < HZ_MASK_TILES; t++) {   /* the drawers' tiles */
            const HzSpriteArt *s = &a->sprite_art[t];
            int tile = HZ_MASK_FIRST + t;
            if (s->frame == f + 1) {
                is_tile((tile < 0x500) ? sprite : hud,
                        tile - ((tile < 0x500) ? 0x240 : 0x500),
                        s->col * TILE_W, s->row * TILE_H, false, false);
                tiles++;
            }
        }
        if (tiles != p->w * p->h / PIXELS) {
            fault("%s: %d of its %d tiles are the cartridge's", g_pic.name,
                  tiles, p->w * p->h / PIXELS);
        }
        picture_end();
    }

    static const u16 GROUND[1] = { 0x5FF };
    static u16 bars[16];
    for (int k = 0; k < 15; k++) {
        bars[k] = (u16)(0x5B0 + k);
    }
    return in_order(&a->art_radar_blank, line1, sprite,
                    OLD_RADAR_BLANK / OLD_TILE, 64, "art/radar/blank")
        && in_order(&a->art_font, line1, font, 0, HZ_FONT_TILES,
                    "art/fonts/game")
        && by_words(&a->art_frame, line1, hud, OLD_FRAME_WORDS, 12,
                    "art/windows/frame")
        && by_words(&a->art_gauge, line1, hud, bars, 16, "art/windows/gauge")
        && by_words(&a->art_side_panel, line1, hud, &SIDE_PANEL_TILES[0][0],
                    40, "art/windows/side_panel")
        && by_words(&a->art_loading, line1, hud, GROUND, 1,
                    "art/windows/loading")
        && by_words(&a->art_hud_frame, line1, hud, &a->hud_frame[0][0],
                    HZ_HUD_ROWS * HZ_HUD_COLS, "art/screens/hud_frame");
}

/* -- the title, the options and the endings -------------------------------- */

static bool screens(const HzAssets *a, const OldTiles *o, const HzRom *rom)
{
    const HzMenuAssets *m = &a->menu;
    const HzEndingAssets *e = &a->ending;
    const struct {
        const char *name, *art;
        int entry;
        u32 table;
        const u8 *want;
        int tiles;
        const Picture *p;
        u32 line;               /* its palette's; 0: the logo's own */
    } PLAIN[] = {
        { "RLE_TankPhotos", "art/screens/title_photo", 0, EXR_RLE_TankPhotos,
          o->title_photo, 1120, &m->art_title_photo, EXR_TankPhotoPalette },
        { "RLE_TankPhotos", "art/screens/winner_photo", 1,
          EXR_RLE_TankPhotos, o->winner_photo, 1120, &m->art_winner_photo,
          EXR_WinnerPhotoPalette },
        { "RLE_MenuGfx", "art/fonts/menu", 0, EXR_RLE_MenuGfx, o->menu_font,
          256, &m->art_font, EXR_MenuPalette },
        { "RLE_MenuGfx", "art/screens/title_logo", 2, EXR_RLE_MenuGfx,
          o->title_logo, 319, &m->art_title_logo, 0 },
        { "RLE_MenuGfx", "art/fonts/story", 3, EXR_RLE_MenuGfx,
          o->story_font, 80, &e->art_font, EXR_EndingTextPalette },
        { "RLE_MenuGfx", "art/screens/ende", 4, EXR_RLE_MenuGfx, o->ende, 64,
          &e->art_ende, EXR_EndingTextPalette },
        { "RLE_EndingPictures", "art/screens/still_life", 0,
          EXR_RLE_EndingPictures, o->picture[0], 1120, &e->art_pictures[0],
          EXR_EndingPaletteStillLife },
        { "RLE_EndingPictures", "art/screens/grave", 1,
          EXR_RLE_EndingPictures, o->picture[1], 1120, &e->art_pictures[1],
          EXR_EndingPaletteGrave },
        { "pack_forest", "art/screens/forest", 0, EXR_pack_forest, o->forest,
          1120, &e->art_forest, EXR_ForestPalette },
    };
    u16 line[16];
    for (size_t i = 0; i < sizeof PLAIN / sizeof PLAIN[0]; i++) {
        Block *b = block(PLAIN[i].name, PLAIN[i].entry, PLAIN[i].table,
                         PLAIN[i].want, PLAIN[i].tiles);
        for (int k = 0; k < 16; k++) {      /* the logo's: its 320th tile */
            line[k] = hz_rd16(o->title_logo + 319 * OLD_TILE + k * 2);
        }
        if (PLAIN[i].line != 0) {
            line_at(rom, PLAIN[i].line, line);
        }
        if (b == NULL || !in_order(PLAIN[i].p, line, b, 0, PLAIN[i].tiles,
                                   PLAIN[i].art)) {
            return false;
        }
    }

    /* SEGA's logo, 12 x 4; the copyright lines, 16 tiles over 24 */
    Block *b = block("RLE_MenuGfx", 1, EXR_RLE_MenuGfx, o->title_gfx,
                     OLD_TITLE_GFX / OLD_TILE);
    line_at(rom, EXR_SegaLogoPalette, line);
    if (b == NULL || !in_order(&m->art_sega_logo, line, b, 0, 48,
                               "art/screens/sega_logo")) {
        return false;
    }
    line_at(rom, EXR_CopyrightPalette, line);
    for (int n = 0; n < 2; n++) {
        if (!picture(&m->art_copyright[n], line, "art/screens/copyright%s",
                     n ? "_japan" : "")) {
            return false;
        }
        for (int k = 0; k < 40; k++) {
            is_tile(b, 48 + n * 40 + k, ((k < 16) ? k : k - 16) * TILE_W,
                    (k < 16) ? 0 : TILE_H, false, false);
        }
        picture_end();
    }

    /* WINNER's font: a character's 2 x 2 tiles down each column, 8 a row */
    b = block("RLE_WinnerFont", 0, EXR_RLE_WinnerFont, o->winner_font, 256);
    line_at(rom, EXR_WinnerPalette + 64, line);
    if (b == NULL || !picture(&m->art_winner_font, line, "art/fonts/winner")) {
        return false;
    }
    for (int t = 0; t < 256; t++) {
        int c = t / 4;
        is_tile(b, t, (c % 8 * 2 + t % 4 / 2) * TILE_W,
                (c / 8 * 2 + t % 2) * TILE_H, false, false);
    }
    picture_end();
    return true;
}

/* -- the maps -------------------------------------------------------------- */

/* A block of the map's own: its spare ones are $FExx and $FFFF through. */
static bool block_own(const HzMapAssets *m, int b)
{
    for (int i = 0; i < BLOCK_PLACES; i++) {
        if (m->blocks[b][i] < 0xFE00) {
            return true;
        }
    }
    return false;
}

static int place_x(int b, int i)
{
    return b % BLOCK_ACROSS * BLOCK_SIZE + i % 4 * TILE_W;
}

static int place_y(int b, int i)
{
    return b / BLOCK_ACROSS * BLOCK_SIZE + i / 4 * TILE_H;
}

/* blocks_over.png: over the units are the tiles below $40 that draw. */
static void over_units(const BlockSheet *s, const HzMapAssets *m,
                       const PackBlock *tiles, int n)
{
    for (int k = 0; k < BLOCK_COUNT * BLOCK_PLACES; k++) {
        int b = k / BLOCK_PLACES;
        int i = k % BLOCK_PLACES;
        int t = m->blocks[b][i] & 0x1FF;
        bool over = false;
        for (int px = 0; px < PIXELS; px++) {
            over = over || (block_own(m, b) && t < 0x40
                            && want_px(tiles, t, px) != 0);
        }
        for (int px = 0; px < PIXELS; px++) {
            int at = (place_y(b, i) + px / 8) * s->blocks.w + place_x(b, i)
                   + px % 8;
            if ((s->over != NULL && s->over[at] != 0) != over) {
                fault("map %d's blocks_over.png: block %d, place %d should "
                      "be %s the units", n, b, i, over ? "over" : "under");
                return;
            }
        }
    }
}

/* What the map's animated-tile records show, step by step (old_anim_run,
 * on tiles that hold their own numbers), against blocks.json's pieces: a
 * place moves where they say, mirrored as its word, and shows the picture of
 * the tile they put there. */
static bool moves(const OldTiles *o, const HzMapAssets *m, Block *tiles,
                  int n)
{
    static OldTiles numbers;
    static OldAnim anim;
    static u8 vram[VDP_VRAM_SIZE];
    static u8 done[HZ_BLOCKS][1024];    /* a tile's picture read */
    const BlockSheet *s = &m->art_blocks;
    memcpy(numbers.map_anim[n], o->map_anim[n], sizeof numbers.map_anim[n]);
    for (int t = 0; t < HZ_BLOCKS; t++) {
        numbers.map_tiles[n][t * OLD_TILE] = (u8)(t >> 8);
        numbers.map_tiles[n][t * OLD_TILE + 1] = (u8)t;
    }
    memset(done, 0, sizeof done);
    memset(vram, 0, sizeof vram);
    old_anim_init(&anim, &numbers, n, vram);
    bool drawn = s->anim.rgba != NULL;
    if (drawn && !picture(&s->anim, m->palette, "maps/%s/anim.png",
                          hz_map_folder(n))) {
        return false;
    }
    for (int step = 0; step <= MOVES_FOLLOWED; step++) {
        old_anim_run(&anim, (u32)step, vram);
        for (int k = 0; k < BLOCK_COUNT * BLOCK_PLACES; k++) {
            u16 word = m->blocks[k / BLOCK_PLACES][k % BLOCK_PLACES];
            u16 move = s->moves[k];
            int slot = word & 0x1FF;
            int shows = hz_rd16(vram + slot * OLD_TILE);
            if (!block_own(m, k / BLOCK_PLACES)) {
                shows = slot;           /* nothing draws it */
            }
            if (move == 0) {
                if (shows != slot) {
                    fault("map %d, block %d, place %d: still, but the "
                          "records move it at step %d", n, k / BLOCK_PLACES,
                          k % BLOCK_PLACES, step);
                    return true;
                }
                continue;
            }
            const AnimPiece *p = &s->piece[(move & BLOCK_MOVES_PIECE) - 1];
            int pic = p->picture[(step > 0 ? step - 1 : 0) % p->steps];
            if (((move & BLOCK_MOVES_H) != 0) != ((word & 0x0800) != 0)
                || ((move & BLOCK_MOVES_V) != 0) != ((word & 0x1000) != 0)) {
                fault("map %d, block %d, place %d: not mirrored as its word",
                      n, k / BLOCK_PLACES, k % BLOCK_PLACES);
                return true;
            }
            if (!done[shows][pic]) {
                done[shows][pic] = 1;
                is_tile(tiles, shows, pic % ANIM_ACROSS * TILE_W,
                        pic / ANIM_ACROSS * TILE_H, false, false);
            }
        }
    }
    if (drawn) {
        picture_end();
    }
    return true;
}

static bool maps(const HzAssets *a, const OldTiles *o, const HzRom *rom)
{
    for (int n = 0; n < HZ_MAPS; n++) {
        const HzMapAssets *m = &a->map[n];
        u16 line[16];
        line_at(rom, EXR_MapPalettes + (u32)n * 32, line);
        Block *tiles = block("pack_map_tiles", n, EXR_pack_map_tiles,
                             o->map_tiles[n], HZ_BLOCKS);
        Block *radar = block("RadarImages", n,
                             EXR_RadarImages + (u32)n * HZ_RADAR_IMAGE,
                             o->map_radar[n], HZ_RADAR_IMAGE / OLD_TILE);
        if (tiles == NULL || radar == NULL
            || !picture(&m->art_blocks.blocks, line, "maps/%s/blocks.png",
                        hz_map_folder(n))) {
            return false;
        }
        for (int k = 0; k < BLOCK_COUNT * BLOCK_PLACES; k++) {
            int b = k / BLOCK_PLACES;
            int i = k % BLOCK_PLACES;
            u16 word = m->blocks[b][i];
            if (block_own(m, b)) {
                is_tile(tiles, word & 0x1FF, place_x(b, i), place_y(b, i),
                        (word & 0x0800) != 0, (word & 0x1000) != 0);
            }
        }
        picture_end();
        over_units(&m->art_blocks, m, tiles->to, n);
        char name[64];
        snprintf(name, sizeof name, "art/radar/%s", hz_map_folder(n));
        if (!moves(o, m, tiles, n)
            || !in_order(&m->art_radar, line, radar, 0, 64, name)) {
            return false;
        }
    }
    return true;
}

/* -- all of it ------------------------------------------------------------- */

/* What each block's pictures leave out, against LEFT_OUT. */
static void left_out(void)
{
    for (int i = 0; i < g_pack->blocks; i++) {
        const PackBlock *b = &g_pack->block[i];
        int blank = 0;
        int unshown = 0;
        int alike = 0;
        for (size_t k = 0; k < sizeof LEFT_OUT / sizeof LEFT_OUT[0]; k++) {
            if (strcmp(LEFT_OUT[k].name, b->name) == 0) {
                blank = LEFT_OUT[k].blank;
                unshown = LEFT_OUT[k].unshown;
                alike = LEFT_OUT[k].alike;
            }
        }
        if (b->blank != blank || b->unshown != unshown || b->alike != alike) {
            fault("%s: no picture shows %d blank tiles and %d drawn ones "
                  "(%d and %d known of), and %d pixels are one of two alike "
                  "(%d)", b->name, b->blank, b->unshown, blank, unshown,
                  b->alike, alike);
        }
    }
}

bool pack_art(PackArt *pack, const HzAssets *a, const OldTiles *o,
              const HzRom *rom)
{
    memset(pack, 0, sizeof *pack);
    memset(g_blocks, 0, sizeof g_blocks);
    g_pack = pack;
    bool ok = sprites(a, o, rom) && screens(a, o, rom) && maps(a, o, rom);
    for (int i = 0; i < pack->blocks; i++) {
        if (ok) {
            finish(&g_blocks[i]);
        }
        free(g_blocks[i].can);
        free(g_blocks[i].shown);
    }
    free(g_pic.covered);
    g_pic.covered = NULL;
    if (ok) {
        left_out();
    }
    return ok;
}

void pack_art_free(PackArt *pack)
{
    for (int i = 0; i < pack->blocks; i++) {
        free(pack->block[i].packed);
    }
    memset(pack, 0, sizeof *pack);
}
