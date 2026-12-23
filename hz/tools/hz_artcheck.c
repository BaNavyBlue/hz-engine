/* (Session 90) Every sprite and menu picture the game has, drawn from its
 * picture and held to the tiles it was made from (docs/hackable.md, step
 * 3, piece 4): each frame of assets/art/units/, art/sprites/ and
 * art/menu/, in each palette line it is drawn in and each way it is
 * flipped, alone on a screen, through the game's own lookup (sprite_art)
 * and the colour check. A game shows only some of them. Then what is left:
 * the sprite tiles ($240-$5FF) that draw something and that no picture
 * covers.
 * Each frame is drawn again from a picture painted over in memory: drawn
 * where the stock one isn't, holes in what it draws, in a colour no
 * palette has. Every pixel of the screen must be as painted (its shape and
 * its colour the picture's, whatever the tiles say), as a mod's would be.
 *
 * (Session 91) And the maps (piece 5): every block of each map's own, laid
 * out and drawn as the game draws a view, at every step of what moves
 * there (until each piece has come round, and once more), held to its
 * tiles as the game's own animation leaves them; then with the block sheet
 * and the moving pictures painted over, and the mask that puts a block
 * over the units, sprites behind it: each pixel as painted, or the
 * sprite's.
 *
 * (Session 92) And what the screens name parts of (piece 6): every part of
 * every font, of the order menu's frame, its side panels, the gauges' bars
 * and the loading screen's ground, in each palette line it is drawn in;
 * the HUD strip; the order menu's radar of what is round the mech, with
 * dots on it; each held to its tiles, then painted over. The Esc screen,
 * page by page and a notice, drawn from the sheets and from the tiles, the
 * same; then painted over. No sprite or HUD tile that draws something may
 * be left with no picture.
 *
 * (Session 93) And with PIXELS on, what each sprite is hit by (hitmask.c):
 * exactly where its picture is drawn, stock and painted over.
 *
 * (Session 95) The game has no tiles now, so they come from tools/
 * old_tiles.c, which reads the sheets the pictures were made from: each
 * stock drawing is drawn a second time from them alone (old_compose), every
 * pixel to be drawn in both or in neither and in one colour. The Esc
 * screen, held to its tiles before they went, is only painted over.
 *
 *   hz_artcheck [ASSETS]      no ROM; exit 1: a picture differs, a frame
 *                             nothing drew, a tile with no picture, or a
 *                             shape that isn't its picture's
 */
#include "old_tiles.h"
#include "../src/game/sysmenu.h"
#include "../src/game/tables.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static HzAssets          g_assets;
static OldTiles          g_old;
static OldAnim           g_anim;
static u8                g_vram[VDP_VRAM_SIZE];     /* tile n at n * 32 */
static u8                g_tidx[SCREEN_W * SCREEN_H];   /* from the tiles */
static Video             g_video;
static HzGame            g_game;
static VideoPictureFrame g_pics;
static u8                g_idx[SCREEN_W * SCREEN_H];
static Rgb8              g_rgb[SCREEN_W * SCREEN_H];
static bool              g_drawn[HZ_ART_FRAMES];
static u8                g_covered[HZ_MASK_TILES];
static int               g_shown, g_painted, g_shapes, g_bad;

static const Rgb8 PAINT = { 0x35, 0xC9, 0x6B };         /* off the DAC */
#define PAINT_MOST (320 * 64)       /* pixels: the biggest, the HUD strip
                                       and the fonts */

/* `count` tiles from tile `first` on, for old_compose. */
static void load(int first, const u8 *tiles, int count)
{
    memcpy(g_vram + first * OLD_TILE, tiles, (size_t)count * OLD_TILE);
}

/* The screen as it stands from its tiles alone, against the one just
 * composed (g_idx, g_pics), from line `top` on: the pixels that differ. A
 * pixel is drawn in both or in neither, and is the same palette entry; or
 * another of the same colour, as a picture takes the first of two alike
 * (video_picture_entries), if no effect lights either. */
static int unlike_tiles(int top)
{
    const Video *v = &g_video;
    old_compose(v, g_vram, g_tidx);
    video_frame_colour(v, g_idx, &g_pics, NULL, NULL, g_rgb);
    int wrong = 0;
    for (int i = top * SCREEN_W; i < SCREEN_W * SCREEN_H; i++) {
        int t = g_tidx[i];
        int e = g_idx[i];
        const Rgb8 want = cram_to_rgb8(v->colours[t]);
        bool lit = (v->shades[t].glow && v->shades[t].lit)
                || (v->shades[e].glow && v->shades[e].lit);
        wrong += ((t & 15) != 0) != ((e & 15) != 0) || (t != e && lit)
              || memcmp(&g_rgb[i], &want, sizeof want) != 0;
    }
    return wrong;
}

/* `p` painted over into `rgba`: drawn where the stock one isn't, holes in
 * what it draws, its masks gone. The stock one, for paint_off. */
static Picture paint_on(Picture *p, u8 *rgba)
{
    const Picture stock = *p;
    for (int i = 0; i < p->w * p->h; i++) {
        bool drawn = stock.rgba[i * 4 + 3] == 0 || (i / p->w + i) % 3 == 0;
        rgba[i * 4] = PAINT.r;
        rgba[i * 4 + 1] = PAINT.g;
        rgba[i * 4 + 2] = PAINT.b;
        rgba[i * 4 + 3] = drawn ? 255 : 0;
    }
    p->rgba = rgba;
    p->team = NULL;
    p->slots = NULL;
    p->entry = NULL;
    if (!video_picture_entries(p)) {
        printf("a picture could not be painted over\n");
        g_bad++;
    }
    return stock;
}

static void paint_off(Picture *p, const Picture *stock)
{
    free(p->entry);
    *p = *stock;
}

/* The game's tiles and palettes as a game has them: line 0 a map's, its
 * colours 2 and $B the colour cycles'. */
static void set_up(void)
{
    Video *v = &g_video;
    video_start_game(v, false);
    video_display(v, true);
    load(0x240, g_old.sprites, OLD_SPRITES / OLD_TILE);
    load(0x500, g_old.hud, OLD_HUD / OLD_TILE);
    video_load_colours(v, 0, g_assets.map[0].palette, 16);
    video_load_colours(v, 16, g_assets.game_palettes, 48);
    video_glow(v, 2, g_assets.colour_cycles[0][0]);
    video_glow(v, 11, g_assets.colour_cycles[1][0]);
    g_game.assets = &g_assets;
    g_game.video = v;
    g_game.repair = true;
    g_game.fixes = HZ_FIX_REPAIR;
}

/* Picture `p` painted over and drawn as it stands at (left, top), flipped
 * as `flips` (1 across, 2 down); every pixel of the screen as painted. */
static void check_painted_as(Picture *p, const char *name, const char *what,
                             int left, int top, int flips)
{
    static u8 rgba[PAINT_MOST * 4];
    const Picture stock = paint_on(p, rgba);
    video_compose_pictures(&g_video, g_idx, &g_pics);
    video_frame_colour(&g_video, g_idx, &g_pics, NULL, NULL, g_rgb);
    int wrong = 0;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        int x = i % SCREEN_W - left;
        int y = i / SCREEN_W - top;
        bool want = false;
        if (x >= 0 && x < p->w && y >= 0 && y < p->h) {
            int sx = (flips & 1) ? p->w - 1 - x : x;
            int sy = (flips & 2) ? p->h - 1 - y : y;
            want = rgba[(sy * p->w + sx) * 4 + 3] != 0;
        }
        const Rgb8 *c = &g_rgb[i];
        bool drawn = (g_idx[i] & 15) != 0;
        wrong += drawn != want
              || (want && (g_pics.pic[i] == 0 || c->r != PAINT.r
                           || c->g != PAINT.g || c->b != PAINT.b));
    }
    paint_off(p, &stock);
    g_painted++;
    if (wrong != 0 && g_bad++ < 20) {
        printf("%s (%s, flips %d): painted over, %d pixels not as painted\n",
               name, what, flips, wrong);
    }
}

static const char *frame_name(int frame)
{
    static char name[24];
    snprintf(name, sizeof name, "frame %d", frame);
    return name;
}

static void check_painted(int frame, const char *what, int left, int top,
                          int flips)
{
    check_painted_as(&g_assets.art_frames[frame], frame_name(frame), what,
                     left, top, flips);
}

/* The screen as it stands, composed and checked; the `want` pixels `name`
 * draws must be all of it. */
static bool check_as(u32 want, const char *name, const char *what, int a,
                     int b)
{
    VideoColourCheck c;
    memset(&c, 0, sizeof c);
    c.on = true;
    video_compose_pictures(&g_video, g_idx, &g_pics);
    bool ok = video_colour_check(&g_video, g_idx, &g_pics, &c);
    int unlike = unlike_tiles(0);
    u32 drawn = 0;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        drawn += (g_idx[i] & 15) != 0;
    }
    g_shown++;
    if (ok && unlike == 0 && drawn == g_pics.pixels && g_pics.undrawn == 0
        && drawn == want) {
        return true;
    }
    if (g_bad++ < 20) {
        printf("%s (%s, line %d, flips %d): %s; %u pixels drawn, %u "
               "of them the picture's %u; %d not as its tiles\n", name, what,
               a, b, ok ? "its picture"
                        : (c.why != NULL) ? c.why : "a colour differs",
               (unsigned)drawn, (unsigned)g_pics.pixels, (unsigned)want,
               unlike);
    }
    return false;
}

/* What a picture has to draw: nothing in INFANTRY's last dying step. */
static u32 drawn_of(const Picture *p)
{
    u32 want = 0;
    for (int i = 0; i < p->w * p->h; i++) {
        want += p->rgba[i * 4 + 3] != 0;
    }
    return want;
}

static void check(int frame, const char *what, int a, int b)
{
    if (check_as(drawn_of(&g_assets.art_frames[frame]), frame_name(frame),
                 what, a, b)) {
        g_drawn[frame] = true;
    }
}

/* (Session 93) The shape sprite `s` is hit by, as the game makes it
 * (hitmask.c), against where `frame`'s picture is drawn as it stands. */
static void shape_as(int frame, const HzSprite *s, const u16 mechs[2],
                     const char *what)
{
    const Picture *p = &g_assets.art_frames[frame];
    HzShape shape;
    if (frame >= HZ_ART_MECH && frame < HZ_ART_EXPLOSION) {
        HzMech m;
        memset(&m, 0, sizeof m);
        m.form = HZ_FORM_JET;
        m.size = 32;
        m.frame = (u16)(mechs[0] | (s->attr & 0x1800));
        hitmask_mech(&g_game, &m, &shape);
    } else {
        HzUnit u;
        memset(&u, 0, sizeof u);
        u.size = 32;
        u.sprite_attr = s->attr;
        u.sprite_size = s->size_link;
        hitmask_unit(&g_game, &u, &shape);
    }
    int wrong = 0;
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            bool want = false;
            if (x < p->w && y < p->h) {
                int sx = (s->attr & 0x0800) ? p->w - 1 - x : x;
                int sy = (s->attr & 0x1000) ? p->h - 1 - y : y;
                want = p->rgba[(sy * p->w + sx) * 4 + 3] != 0;
            }
            wrong += (((shape.row[y] >> (31 - x)) & 1) != 0) != want;
        }
    }
    g_shapes++;
    if (wrong != 0 && g_bad++ < 20) {
        printf("frame %d (%s, flips %d): hit in %d pixels where it isn't "
               "drawn, or not where it is\n", frame, what,
               (s->attr >> 11) & 3, wrong);
    }
}

static bool shape_is_tiles(int frame)
{
    u32 rows[HZ_ART_ROWS];
    old_shape(&g_old, &g_assets, frame, rows);
    return memcmp(rows, g_assets.art_rows[frame], sizeof rows) == 0;
}

static void check_shape(int frame, const HzSprite *s, const u16 mechs[2])
{
    static u8 rgba[PAINT_MOST * 4];
    Picture *p = &g_assets.art_frames[frame];
    shape_as(frame, s, mechs, "stock");
    const Picture stock = paint_on(p, rgba);
    hz_art_shape(&g_assets, frame);
    if (shape_is_tiles(frame) && drawn_of(&stock) != 0) {
        printf("frame %d: painted over, its shape is still its tiles'\n",
               frame);
        g_bad++;
    }
    shape_as(frame, s, mechs, "painted over");
    paint_off(p, &stock);
    hz_art_shape(&g_assets, frame);
    if (!shape_is_tiles(frame)) {
        printf("frame %d: its shape isn't its tiles'\n", frame);
        g_bad++;
    }
}

/* The sprite of w x h tiles from `tile` that shows art frame `frame`, in
 * palette line `line`, flipped the four ways. */
static void sprite(int frame, u16 tile, int w, int h, int line, int colours,
                   const u16 mechs[2])
{
    for (int flips = 0; flips < 4; flips++) {
        const HzSprite s = {
            .y = 128 + 100, .x = 128 + 100,
            .size_link = (u16)((colours << 12) | ((w - 1) << 10)
                               | ((h - 1) << 8)),
            .attr = (u16)(0x8000 | (line << 13) | (flips << 11) | tile)
        };
        video_sprites_begin(&g_video);
        sprites_show_one(&g_game, &s, mechs);
        if (g_video.sprite[0].art != &g_assets.art_frames[frame]) {
            printf("tile $%X: not drawn from frame %d\n", tile, frame);
            g_bad++;
            return;
        }
        check(frame, "a sprite", line, flips);
        check_painted(frame, "a sprite", 100, 100, flips);
        check_shape(frame, &s, mechs);              /* (session 93) */
    }
    for (int k = 0; k < w * h && tile >= HZ_MASK_FIRST; k++) {
        g_covered[tile - HZ_MASK_FIRST + k] = 1;
    }
}

static void sprites(void)
{
    static const u16 NO_MECH[2] = { 0, 0 };
    for (int t = 0; t < HZ_MASK_TILES; t++) {
        const HzSpriteArt *n = &g_assets.sprite_art[t];
        int f = n->frame - 1;
        if (f < 0 || n->col != 0 || n->row != 0
            || (f >= HZ_ART_MENUUNIT && f < HZ_ART_DIVIDER)) {
            continue;
        }
        const Picture *p = &g_assets.art_frames[f];
        int w = p->w / TILE_W;
        int h = p->h / TILE_H;
        u16 tile = (u16)(HZ_MASK_FIRST + t);
        bool side = p->team != NULL;    /* a unit: line 2 or 3 */
        int first = side ? 2 : (p->slots != NULL) ? 0 : 1;
        for (int line = first; line < first + 1 + side; line++) {
            sprite(f, tile, w, h, line, 0, NO_MECH);
            if (f >= HZ_ART_SUPPLY && f < HZ_ART_SUPPLY + 5) {
                sprite(f - HZ_ART_SUPPLY + HZ_ART_REPAIR, tile, w, h, line, 1,
                       NO_MECH);
            }
            if (f >= HZ_ART_INFANTRY && f < HZ_ART_INFANTRY + 48) {
                sprite(f - HZ_ART_INFANTRY + HZ_ART_MECHANIC, tile, w, h,
                       line, 2, NO_MECH);
            }
        }
    }
    for (int f = 0; f < HZ_MECH_FRAMES; f++) {      /* each side's */
        const u16 mechs[2] = { (u16)f, (u16)f };
        load(0x200, g_old.mech[f], 16);
        load(0x210, g_old.mech[f], 16);
        sprite(HZ_ART_MECH + f, 0x200, 4, 4, 2, 0, mechs);
        sprite(HZ_ART_MECH + f, 0x210, 4, 4, 3, 0, mechs);
    }
    video_sprites_begin(&g_video);
}

/* A picture over the cells the order menu puts it on, its tiles from
 * `tile` down each column. */
static void cells(int frame, u16 tile, int size, int line)
{
    VideoPicture b;
    memset(&b, 0, sizeof b);
    b.picture = &g_assets.art_frames[frame];
    b.layer = LAYER_A;
    b.col = 5;
    b.row = 8;
    b.across = b.rows = (u8)size;
    b.word = (u16)((line << 13) | tile);
    b.down = true;
    video_fill_rows(&g_video, LAYER_A, 0, PLANE_ROWS, cell_from_word(0));
    for (int i = 0; i < size * size; i++) {
        video_set_word(&g_video, LAYER_A, 5 + i / size, 8 + i % size,
                       (u16)(b.word + i));
    }
    video_pictures_clear(&g_video);
    video_picture_bind(&g_video, &b);
    check(frame, "the order menu's", line, 0);
    check_painted(frame, "the order menu's", 5 * TILE_W, 8 * TILE_H, 0);
}

static void menu(void)
{
    for (int k = 0; k < 4; k++) {
        u16 tile = (u16)(0x3A8 + k * 9);
        cells(HZ_ART_MENUUNIT + k, tile, 3, 2);
        cells(HZ_ART_MENUUNIT + k, tile, 3, 3);
        memset(&g_covered[tile - HZ_MASK_FIRST], 1, 9);
    }
    for (int o = 0; o < HZ_ORDERS; o++) {
        int n = g_assets.icon_art[o];
        bool blank = true;
        /* with REPAIR, on here, order 14 is its own (session 92) */
        const u8 *icon = old_order_icon(&g_old, o, true);
        for (int i = 0; i < OLD_ICON; i++) {
            blank = blank && icon[i] == 0;
        }
        if (blank != (n == 0)) {
            printf("order %d: %s\n", o, blank ? "blank, with a picture"
                                              : "an icon with no picture");
            g_bad++;
        }
        if (n != 0) {
            load(0x6A1, icon, 4);
            cells(HZ_ART_ICON + n - 1, 0x6A1, 2, 1);
        }
    }
}

/* -- (session 92) the fonts, the windows and the Esc screen --------------- */

/* A tile that is clear, for the cells round what is checked: tile 0 is a
 * font's digit on the menus. */
#define CLEAR_TILE 0x7FF

static void clear_screen(void)
{
    video_sprites_begin(&g_video);
    video_pictures_clear(&g_video);
    memset(g_vram + CLEAR_TILE * OLD_TILE, 0, OLD_TILE);
    for (int l = 0; l < LAYER_COUNT; l++) {
        video_scroll(&g_video, (LayerId)l, 0, 0);
        video_fill(&g_video, (LayerId)l, cell_from_word(CLEAR_TILE));
    }
}

/* The HUD and sprite tiles a word shows, taken as covered. */
static void cover(u16 word)
{
    int t = (word & 0x7FF) - HZ_MASK_FIRST;
    if (t >= 0 && t < HZ_MASK_TILES) {
        g_covered[t] = 1;
    }
}

/* Every part of a sheet, each where the sheet has it, on `layer` from
 * (0, row) on: part n's cell word is words[n] (0: no part), its line
 * `line`. Held to the tiles, then painted over. */
static void sheet(const char *name, Picture *p, const u16 *words, int line,
                  LayerId layer, int row)
{
    int across = p->w / TILE_W;
    int n = across * (p->h / TILE_H);
    clear_screen();
    for (int k = 0; k < n; k++) {
        if (words[k] != 0) {
            cover(words[k]);
        }
        video_set_part(&g_video, layer, k % across, row + k / across,
                       (words[k] == 0) ? CLEAR_TILE
                           : (u16)((words[k] & 0x9FFF) | (line << 13)), p, k);
    }
    check_as(drawn_of(p), name, "its parts", line, 0);
    check_painted_as(p, name, "its parts", 0, row * TILE_H, 0);
}

/* Words for a sheet of `n` tiles in turn from `first`, of `count` cells. */
static const u16 *in_turn(u16 first, int n, int count)
{
    static u16 words[256];
    for (int k = 0; k < count; k++) {
        words[k] = (k < n) ? (u16)(0x8000 | (first + k)) : 0;
    }
    return words;
}

static void fonts(void)
{
    HzMenuAssets *m = &g_assets.menu;
    HzEndingAssets *e = &g_assets.ending;
    Video *v = &g_video;
    load(0x6B1, g_old.font, HZ_FONT_TILES);
    sheet("the game's font", &g_assets.art_font,
          in_turn(0x6B1, HZ_FONT_TILES, 80), 1, LAYER_A, 6);

    video_start_menus(v);
    video_display(v, true);
    load(0, g_old.menu_font, OLD_BIG_FONT / OLD_TILE);
    video_load_colours(v, 0, m->menu_palette, 64);
    for (int line = 0; line < 2; line++) {
        sheet("the menu font", &m->art_font, in_turn(0, 256, 256), line,
              LAYER_W, 2);
    }
    load(0x580, g_old.winner_font, OLD_BIG_FONT / OLD_TILE);
    video_load_colours(v, 0, m->winner_palette, 48);
    u16 words[256];
    for (int k = 0; k < 256; k++) {     /* 2 x 2 tiles, down each column */
        int col = k % 16;
        int row = k / 16;
        words[k] = (u16)(0x8580 + (row / 2 * 8 + col / 2) * 4 + col % 2 * 2
                         + row % 2);
    }
    for (int line = 0; line < 3; line++) {
        sheet("the winner font", &m->art_winner_font, words, line, LAYER_B,
              2);
    }
    load(0, g_old.story_font, OLD_STORY_FONT / OLD_TILE);
    video_load_colours(v, 0, e->text_palette, 16);
    video_load_colours(v, 16, m->winner_palette, 16);
    for (int line = 0; line < 2; line++) {
        sheet("the story font", &e->art_font, in_turn(0, 80, 80), line,
              LAYER_B, 2);
    }
}

/* The order menu's radar of what is round the mech, its dots plotted into
 * its tiles, bound with them as the menu binds its four pages. */
static void radar(void)
{
    static u8 tiles[HZ_RADAR_IMAGE];
    static u8 paint[2][VIDEO_DOT * VIDEO_DOT * 4];
    memcpy(tiles, g_old.sprites + OLD_RADAR_BLANK, sizeof tiles);
    VideoPicture b;
    memset(&b, 0, sizeof b);
    b.picture = &g_assets.art_radar_blank;
    b.layer = LAYER_A;
    b.col = 5;
    b.across = 8;
    b.rows = 2;
    b.dot = g_assets.art_radar_dot;
    clear_screen();
    static u8 dots[32][32];
    u32 want = 0;
    for (int r = 0; r < 32; r++) {
        for (int c = 0; c < 32; c++) {
            dots[r][c] = (u8)((r * 7 + c * 3) % 5 == 0 ? 1 + (r + c) % 2 : 0);
            for (int k = 0; k < 2 && dots[r][c] != 0; k++) {
                tiles[((r / 4) * 8 + c / 4) * 32 + (r % 4 * 2 + k) * 4
                      + c % 4] = (dots[r][c] == 2) ? 0x33 : 0x55;
            }
            for (int k = 0; k < 4; k++) {
                int at = (r * 2 + k / 2) * 64 + c * 2 + k % 2;
                want += dots[r][c] != 0
                     || g_assets.art_radar_blank.rgba[at * 4 + 3] != 0;
            }
        }
    }
    load(0x300, tiles, 64);
    for (int k = 0; k < 64; k++) {
        cover((u16)(0x4C0 + k));
        video_set_word(&g_video, LAYER_A, 5 + k % 8, 8 + k / 8,
                       (u16)(0x2300 + k));
    }
    for (int page = 0; page < 4; page++) {
        b.row = (s16)(8 + page * 2);
        b.from_row = (u8)(page * 2);
        b.word = (u16)(0x2300 + page * 16);
        memcpy(b.dots, dots[page * 8], sizeof b.dots);
        video_picture_bind(&g_video, &b);
    }
    check_as(want, "the radar round the mech", "its dots on it", 1, 0);

    /* painted over: the dots in one colour with a hole in each, on what
     * the blank shows */
    Picture stock[2];
    for (int s = 0; s < 2; s++) {
        stock[s] = paint_on(&g_assets.art_radar_dot[s], paint[s]);
    }
    video_compose_pictures(&g_video, g_idx, &g_pics);
    video_frame_colour(&g_video, g_idx, &g_pics, NULL, NULL, g_rgb);
    int wrong = 0;
    for (int r = 0; r < 64; r++) {
        for (int c = 0; c < 64; c++) {
            int d = dots[r / 2][c / 2];
            if (d == 0) {
                continue;
            }
            int i = (8 * 8 + r) * SCREEN_W + 5 * 8 + c;
            bool drawn = g_assets.art_radar_dot[d - 1]
                             .rgba[(r % 2 * 2 + c % 2) * 4 + 3] != 0;
            wrong += drawn ? memcmp(&g_rgb[i], &PAINT, sizeof PAINT) != 0
                           : (g_idx[i] & 15) != 0;
        }
    }
    for (int s = 0; s < 2; s++) {
        paint_off(&g_assets.art_radar_dot[s], &stock[s]);
    }
    g_painted++;
    if (wrong != 0) {
        printf("the radar's dots: painted over, %d pixels not as painted\n",
               wrong);
        g_bad++;
    }
}

/* The radar's page of what is round the mech as the menu shows it for some
 * frames after its mode changes: still in its tiles, but in the map's
 * palette line, 0, where the colour cycle lights its box's colour. As its
 * tiles, and painted over, as painted. */
static void radar_other_line(void)
{
    static u8 paint[HZ_RADAR_IMAGE * 2 * 4];      /* 64 x 64 pixels */
    Picture *blank = &g_assets.art_radar_blank;
    clear_screen();
    load(0x300, g_old.sprites + OLD_RADAR_BLANK, 64);
    for (int k = 0; k < 64; k++) {
        video_set_word(&g_video, LAYER_A, 5 + k % 8, 8 + k / 8,
                       (u16)(0x0300 + k));
    }
    VideoPicture b;
    memset(&b, 0, sizeof b);
    b.picture = blank;
    b.any_line = true;
    b.layer = LAYER_A;
    b.col = 5;
    b.row = 8;
    b.across = 8;
    b.rows = 8;
    b.word = 0x0300;
    video_picture_bind(&g_video, &b);
    check_as(drawn_of(blank), "the radar round the mech",
             "in the map's line", 0, 0);

    /* its box alone in the paint: its tiles draw nothing elsewhere */
    const Picture stock = *blank;
    memcpy(paint, stock.rgba, sizeof paint);
    for (size_t i = 0; i < sizeof paint; i += 4) {
        paint[i] = PAINT.r;
        paint[i + 1] = PAINT.g;
        paint[i + 2] = PAINT.b;
    }
    blank->rgba = paint;
    blank->entry = NULL;
    int wrong = !video_picture_entries(blank);
    video_compose_pictures(&g_video, g_idx, &g_pics);
    video_frame_colour(&g_video, g_idx, &g_pics, NULL, NULL, g_rgb);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        wrong += (g_idx[i] & 15) != 0
              && memcmp(&g_rgb[i], &PAINT, sizeof PAINT) != 0;
    }
    paint_off(blank, &stock);
    g_painted++;
    if (wrong != 0) {
        printf("the radar round the mech, in the map's line: painted over, "
               "%d pixels not as painted\n", wrong);
        g_bad++;
    }
}

static void windows(void)
{
    static const u16 FRAME[12] = {      /* OrderMenu_DrawBorder's */
        0x25FC, 0x25FD, 0x2DFC, 0x25AC, 0x2DFE, 0,      0x25FE, 0x25AD,
        0x35FC, 0x35FD, 0x3DFC, 0x25AE
    };
    static const u16 GROUND[1] = { 0x25FF };
    sheet("the order menu's frame", &g_assets.art_frame, FRAME, 1, LAYER_A,
          6);
    sheet("the gauges' bars", &g_assets.art_gauge, in_turn(0x5B0, 15, 16),
          1, LAYER_A, 6);
    sheet("the side panels", &g_assets.art_side_panel,
          &SIDE_PANEL_TILES[0][0], 1, LAYER_A, 6);
    sheet("the loading screen's ground", &g_assets.art_loading, GROUND, 1,
          LAYER_A, 6);
    sheet("the HUD strip", &g_assets.art_hud_frame,
          &g_assets.hud_frame[0][0], 1, LAYER_W, 0);
    radar();
    radar_other_line();
}

/* The Esc screen's page `page` (-1: a notice) over a frame of nothing:
 * the pixels it drew. */
static int menu_page(const SysMenu *stock, int page, u8 *idx, Rgb8 *rgb)
{
    SysMenu m = *stock;
    const SysMenuFrame to = { idx, rgb };
    memset(idx, 0, SCREEN_W * SCREEN_H);
    memset(rgb, 0, SCREEN_W * SCREEN_H * sizeof *rgb);
    if (page < 0) {
        sysmenu_draw_notice(&m, &to, "0123456789 WAITING.", "FOR: [RIVAL]");
    } else {
        m.open = true;
        m.page = page;
        sysmenu_draw(&m, &to);
    }
    int drawn = 0;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        drawn += idx[i] != 0;
    }
    return drawn;
}

static void esc_screen(void)
{
    static SysMenu m;
    static u8 paint[2][PAINT_MOST * 4];
    sysmenu_init(&m, &g_assets);
    for (int page = -1; page <= SYSMENU_PAGE_NETWORK; page++) {
        /* painted over, all it draws is the paint on black */
        const Picture font = paint_on(&g_assets.art_font, paint[0]);
        const Picture strip = paint_on(&g_assets.art_hud_frame, paint[1]);
        menu_page(&m, page, g_idx, g_rgb);
        int painted = 0;
        int wrong = 0;
        for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
            if (g_idx[i] == 0 || g_idx[i] == OVERLAY_BASE) {
                continue;
            }
            painted++;
            wrong += memcmp(&g_rgb[i], &PAINT, sizeof PAINT) != 0;
        }
        paint_off(&g_assets.art_font, &font);
        paint_off(&g_assets.art_hud_frame, &strip);
        g_painted++;
        if (painted == 0 || wrong != 0) {
            printf("the Esc screen's page %d: painted over, %d of %d pixels "
                   "not as painted\n", page, wrong, painted);
            g_bad++;
        }
    }
}

/* -- (session 91) the maps' blocks ---------------------------------------- */

#define VIEW_COLS  10           /* blocks across and down a view */
#define VIEW_ROWS  6
#define VIEW_TOP   32           /* the screen's lines over it: the HUD's */
#define VIEWS      ((BLOCK_COUNT + VIEW_COLS * VIEW_ROWS - 1) \
                    / (VIEW_COLS * VIEW_ROWS))
#define UNDER_TILE 0x240        /* the sprites under a painted map: colour */
#define UNDER_LINE 1            /* 5 of line 1 all over */

static const Rgb8 PAINT_SHEET = { 0x35, 0xC9, 0x6B };       /* off the DAC */
static const Rgb8 PAINT_ANIM  = { 0xD3, 0x47, 0x99 };
static int g_views, g_map_painted;

/* Is block b the map's own? Its spare ones are $FExx and $FFFF through. */
static bool block_own(const HzMapAssets *m, int b)
{
    bool own = false;
    for (int i = 0; i < BLOCK_PLACES; i++) {
        own = own || m->blocks[b][i] < 0xFE00;
    }
    return own;
}

/* Map n as the game loads it (game_load_map_step), its layout the map's own
 * blocks in order, VIEW_COLS a row. */
static void map_set_up(int n)
{
    const HzMapAssets *m = &g_assets.map[n];
    HzGame *g = &g_game;
    Video *v = &g_video;
    video_start_game(v, false);
    video_load_colours(v, 0, m->palette, 16);
    video_load_colours(v, 16, g_assets.game_palettes, 48);
    memcpy(g->blocks, m->blocks, sizeof g->blocks);
    old_anim_init(&g_anim, &g_old, n, g_vram);
    video_blocks(v, &m->art_blocks);
    int blank = 0;
    while (!block_own(m, blank)) {
        blank++;
    }
    for (int i = 0; i < HZ_LAYOUT_SIZE * HZ_LAYOUT_SIZE; i++) {
        g->layout[i / HZ_LAYOUT_SIZE][i % HZ_LAYOUT_SIZE] = (u16)blank;
    }
    for (int b = 0; b < BLOCK_COUNT; b++) {
        if (block_own(m, b)) {
            g->layout[b / VIEW_COLS][b % VIEW_COLS] = (u16)b;
        }
    }
    g->unit_ai_group = 0;               /* a frame the pieces move on */
    g->split_screen = 0;
}

/* The layout's view `k` (VIEW_ROWS rows of blocks each), drawn as the game
 * draws the wide view, its corner at the screen's left under the HUD. */
static void view_draw(int k)
{
    HzGame *g = &g_game;
    g->camera[0].x = 8;
    g->camera[0].y = (s16)(8 + k * VIEW_ROWS * BLOCK_SIZE);
    g->scroll_x[0] = g->scroll_y[0] = 8;
    map_draw_view_wide(g);
    video_scroll(&g_video, LAYER_A, 0, 0);
    video_display(&g_video, true);
}

static bool view_moves(const BlockSheet *s, int k)
{
    for (int i = 0; i < VIEW_ROWS * VIEW_COLS; i++) {
        int b = g_game.layout[k * VIEW_ROWS + i / VIEW_COLS][i % VIEW_COLS];
        for (int p = 0; p < BLOCK_PLACES; p++) {
            if (s->moves[b * BLOCK_PLACES + p] != 0) {
                return true;
            }
        }
    }
    return false;
}

/* The view held to its tiles: every pixel they draw its block's, in their
 * colour. */
static void view_check(int n, int k, int step)
{
    VideoColourCheck c;
    memset(&c, 0, sizeof c);
    c.on = true;
    video_compose_pictures(&g_video, g_idx, &g_pics);
    bool ok = video_colour_check(&g_video, g_idx, &g_pics, &c);
    int other = 0;
    for (int i = VIEW_TOP * SCREEN_W; i < SCREEN_W * SCREEN_H; i++) {
        other += (g_idx[i] & 15) != 0 && g_pics.pic[i] != VIDEO_PIC_BLOCK;
    }
    int unlike = unlike_tiles(VIEW_TOP);
    g_views++;
    if ((!ok || other != 0 || unlike != 0) && g_bad++ < 20) {
        printf("map %d, blocks %d on, step %d: %s; %d pixels no block's "
               "picture gave, %d not as the tiles\n", n,
               k * VIEW_ROWS * VIEW_COLS, step,
               ok ? "drawn"
                  : (c.why != NULL) ? c.why : "a colour differs", other,
               unlike);
    }
}

/* A step of what moves, as a frame of the game makes it. */
static void map_step(void)
{
    map_animate(&g_game);
    old_anim_run(&g_anim, g_video.block_step, g_vram);
}

/* Is pixel (x, y) of a painted picture drawn; and over the units? */
static bool paint_drawn(int x, int y)
{
    return (x * 3 + y * 5) % 7 != 0;
}

static bool paint_over(int x, int y)
{
    return ((x / 3) ^ (y / 5)) & 1;
}

static bool paint(Picture *p, u8 *rgba, Rgb8 colour)
{
    for (int i = 0; i < p->w * p->h; i++) {
        rgba[i * 4] = colour.r;
        rgba[i * 4 + 1] = colour.g;
        rgba[i * 4 + 2] = colour.b;
        rgba[i * 4 + 3] = paint_drawn(i % p->w, i / p->w) ? 255 : 0;
    }
    p->rgba = rgba;
    p->slots = NULL;
    p->entry = NULL;
    return video_picture_entries(p);
}

/* View k of the map painted over, `steps` steps on: what screen pixel (x,
 * y) shows. */
static int painted_wrong(const BlockSheet *s, int k, int steps)
{
    int wrong = 0;
    for (int i = 0; i < SCREEN_W * (SCREEN_H - VIEW_TOP); i++) {
        int x = i % SCREEN_W;
        int y = i / SCREEN_W;
        int b = g_game.layout[k * VIEW_ROWS + y / 32][x / 32];
        int sx = (b % BLOCK_ACROSS) * 32 + x % 32;
        int sy = (b / BLOCK_ACROSS) * 32 + y % 32;
        u16 moves = s->moves[b * BLOCK_PLACES + (y % 32 / 8) * 4
                             + x % 32 / 8];
        bool drawn = paint_drawn(sx, sy);
        Rgb8 want = PAINT_SHEET;
        if (moves != 0) {
            const AnimPiece *p = &s->piece[(moves & BLOCK_MOVES_PIECE) - 1];
            int pic = p->picture[(steps - 1) % p->steps];
            int tx = (moves & BLOCK_MOVES_H) ? 7 - x % 8 : x % 8;
            int ty = (moves & BLOCK_MOVES_V) ? 7 - y % 8 : y % 8;
            drawn = paint_drawn((pic % ANIM_ACROSS) * 8 + tx,
                                (pic / ANIM_ACROSS) * 8 + ty);
            want = PAINT_ANIM;
        }
        int at = VIEW_TOP * SCREEN_W + i;
        const Rgb8 *c = &g_rgb[at];
        if (drawn && paint_over(sx, sy)) {
            wrong += g_pics.pic[at] != VIDEO_PIC_BLOCK || c->r != want.r
                  || c->g != want.g || c->b != want.b;
        } else {
            wrong += g_idx[at] != UNDER_LINE * 16 + 5;
        }
    }
    return wrong;
}

static void map_painted(int n)
{
    static u8 sheet[BLOCK_COUNT * BLOCK_SIZE * BLOCK_SIZE * 4];
    static u8 over[BLOCK_COUNT * BLOCK_SIZE * BLOCK_SIZE];
    static u8 anim[ANIM_ACROSS * 8 * 1024 * 4];
    BlockSheet *s = &g_assets.map[n].art_blocks;
    const Picture stock = s->blocks, stock_anim = s->anim;
    u8 *stock_over = s->over;
    for (int i = 0; i < s->blocks.w * s->blocks.h; i++) {
        over[i] = paint_over(i % s->blocks.w, i / s->blocks.w) ? 15 : 0;
    }
    s->over = over;
    bool ok = paint(&s->blocks, sheet, PAINT_SHEET)
           && (stock_anim.rgba == NULL || paint(&s->anim, anim, PAINT_ANIM));

    static u8 solid_rgba[32 * 32 * 4], solid_slots[32 * 32];
    static Picture solid = { .w = 32, .h = 32, .rgba = solid_rgba,
                             .slots = solid_slots };
    memset(solid_rgba, 255, sizeof solid_rgba);
    memset(solid_slots, 5, sizeof solid_slots);
    ok = video_picture_entries(&solid) && ok;
    map_set_up(n);
    video_sprites_begin(&g_video);
    for (int i = 0; i < VIEW_COLS * VIEW_ROWS; i++) {
        const Sprite u = {
            .x = (s16)(i % VIEW_COLS * 32),
            .y = (s16)(VIEW_TOP + i / VIEW_COLS * 32),
            .tile = UNDER_TILE, .w = 4, .h = 4, .pal = UNDER_LINE,
            .art = &solid
        };
        ok = ok && video_sprite_push(&g_video, &u);
    }
    video_sprites_game(&g_video);
    for (int step = 1; ok && step <= 3; step++) {
        map_step();
        for (int k = 0; k < VIEWS; k++) {
            view_draw(k);
            video_compose_pictures(&g_video, g_idx, &g_pics);
            video_frame_colour(&g_video, g_idx, &g_pics, NULL, NULL, g_rgb);
            int wrong = painted_wrong(s, k, step);
            g_map_painted++;
            if (wrong != 0 && g_bad++ < 20) {
                printf("map %d, blocks %d on, step %d: painted over, %d "
                       "pixels not as painted\n", n,
                       k * VIEW_ROWS * VIEW_COLS, step, wrong);
            }
        }
    }
    if (!ok) {
        printf("map %d: could not be painted over\n", n);
        g_bad++;
    }
    free(s->blocks.entry);
    free(s->anim.entry);
    s->blocks = stock;
    s->anim = stock_anim;
    s->over = stock_over;
}

static void maps(void)
{
    for (int n = 0; n < HZ_MAPS; n++) {
        const BlockSheet *s = &g_assets.map[n].art_blocks;
        if (s->blocks.entry == NULL) {
            printf("map %d: no pictures of its blocks\n", n);
            g_bad++;
            continue;
        }
        map_set_up(n);
        int most = 0;
        for (int k = 0; k < s->piece_count; k++) {
            most = (s->piece[k].steps > most) ? s->piece[k].steps : most;
        }
        for (int step = 0; step <= 2 * most; step++) {
            for (int k = 0; k < VIEWS; k++) {
                if (step == 0 || view_moves(s, k)) {
                    view_draw(k);
                    view_check(n, k, step);
                }
            }
            map_step();
        }
        map_painted(n);
    }
    video_sprites_begin(&g_video);
}

/* A sprite or HUD tile as its sheet has it. */
static const u8 *tile_of(int t)
{
    return (t < 0x500) ? g_old.sprites + (t - 0x240) * OLD_TILE
                       : g_old.hud + (t - 0x500) * OLD_TILE;
}

/* The sprite and HUD tiles that draw something and no picture covers, as
 * runs: none (session 92). */
static void left(void)
{
    int from = -1;
    for (int t = 0; t <= HZ_MASK_TILES; t++) {
        bool open = false;
        for (int r = 0; t < HZ_MASK_TILES && r < 8; r++) {
            const u8 *row = tile_of(HZ_MASK_FIRST + t) + r * 4;
            open = open || (!g_covered[t]
                            && (row[0] | row[1] | row[2] | row[3]) != 0);
        }
        if (open && from < 0) {
            from = t;
        } else if (!open && from >= 0) {
            printf("tiles $%X-$%X: no picture\n", HZ_MASK_FIRST + from,
                   HZ_MASK_FIRST + t - 1);
            g_bad++;
            from = -1;
        }
    }
}

int main(int argc, char **argv)
{
    const char *dir = (argc > 1) ? argv[1] : "assets";
    if (!hz_assets_load(&g_assets, dir) || !old_tiles_load(&g_old, dir)) {
        return 1;
    }
    set_up();
    sprites();
    menu();
    windows();
    fonts();
    esc_screen();
    int missing = 0;
    for (int f = 0; f < HZ_ART_FRAMES; f++) {
        if (!g_drawn[f]) {
            printf("frame %d: never drawn right\n", f);
            missing++;
        }
    }
    left();
    maps();
    printf("artcheck: %d views of the maps' blocks, their steps with them, "
           "%d painted over\n", g_views, g_map_painted);
    printf("artcheck: %d frames, the fonts and windows in %d drawings, %s; "
           "%d painted over, %s\n",
           HZ_ART_FRAMES, g_shown,
           (g_bad == 0 && missing == 0) ? "each as its tiles" : "SOME DIFFER",
           g_painted, (g_bad == 0) ? "each as painted" : "or this");
    printf("artcheck: %d shapes hit with PIXELS, %s\n", g_shapes,
           (g_bad == 0) ? "each where its picture is drawn" : "or this");
    return g_bad != 0 || missing != 0;
}
