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
 *   hz_artcheck [ASSETS]      no ROM; exit 1: a picture differs, or a
 *                             frame nothing drew
 */
#include "../src/game/game.h"
#include "../src/game/tables.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static HzAssets          g_assets;
static Video             g_video;
static HzGame            g_game;
static VideoPictureFrame g_pics;
static u8                g_idx[SCREEN_W * SCREEN_H];
static Rgb8              g_rgb[SCREEN_W * SCREEN_H];
static bool              g_drawn[HZ_ART_FRAMES];
static u8                g_covered[HZ_MASK_TILES];
static int               g_shown, g_painted, g_bad;

/* The game's tiles and palettes as a game has them: line 0 a map's, its
 * colours 2 and $B the colour cycles'. */
static void set_up(void)
{
    Video *v = &g_video;
    video_start_game(v, false);
    video_display(v, true);
    video_load_tiles(v, 0x240, g_assets.sprite_tiles,
                     sizeof g_assets.sprite_tiles / 32);
    video_load_tiles(v, 0x500, g_assets.hud_tiles,
                     sizeof g_assets.hud_tiles / 32);
    video_load_colours(v, 0, g_assets.map[0].palette, 16);
    video_load_colours(v, 16, g_assets.game_palettes, 48);
    video_glow(v, 2, g_assets.colour_cycles[0][0]);
    video_glow(v, 11, g_assets.colour_cycles[1][0]);
    g_game.assets = &g_assets;
    g_game.video = v;
    g_game.repair = true;
    g_game.fixes = HZ_FIX_REPAIR;
    repair_set_colours(&g_game);
}

/* `frame` painted over and drawn as it stands at (left, top), flipped as
 * `flips` (1 across, 2 down); every pixel of the screen as painted. */
static void check_painted(int frame, const char *what, int left, int top,
                          int flips)
{
    static const Rgb8 PAINT = { 0x35, 0xC9, 0x6B };     /* off the DAC */
    static u8 rgba[64 * 64 * 4];
    Picture *p = &g_assets.art_frames[frame];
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
    bool ok = video_picture_entries(p);
    if (ok) {
        video_compose_pictures(&g_video, g_idx, &g_pics);
        video_frame_colour(&g_video, g_idx, &g_pics, NULL, g_rgb);
    }
    int wrong = 0;
    for (int i = 0; ok && i < SCREEN_W * SCREEN_H; i++) {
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
    free(p->entry);
    *p = stock;
    g_painted++;
    if ((!ok || wrong != 0) && g_bad++ < 20) {
        printf("frame %d (%s, flips %d): painted over, %d pixels not as "
               "painted\n", frame, what, flips, wrong);
    }
}

/* The screen as it stands, composed and checked; `frame`'s pixels must be
 * all of it. */
static void check(int frame, const char *what, int a, int b)
{
    VideoColourCheck c;
    memset(&c, 0, sizeof c);
    c.on = true;
    video_compose_pictures(&g_video, g_idx, &g_pics);
    bool ok = video_colour_check(&g_video, g_idx, &g_pics, &c);
    u32 tiles = 0;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        tiles += (g_idx[i] & 15) != 0;
    }
    g_shown++;
    /* what the picture has to draw: nothing in INFANTRY's last dying step */
    const Picture *p = &g_assets.art_frames[frame];
    u32 want = 0;
    for (int i = 0; i < p->w * p->h; i++) {
        want += p->rgba[i * 4 + 3] != 0;
    }
    if (ok && tiles == g_pics.pixels && tiles == want) {
        g_drawn[frame] = true;
        return;
    }
    if (g_bad++ < 20) {
        printf("frame %d (%s, line %d, flips %d): %s; %u pixels drawn, %u "
               "of them the picture's %u\n", frame, what, a, b,
               ok ? "not all its picture's"
                  : (c.why != NULL) ? c.why : "a colour differs",
               (unsigned)tiles, (unsigned)g_pics.pixels, (unsigned)want);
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
        video_load_tiles(&g_video, 0x200, g_assets.mech_frames[f], 16);
        video_load_tiles(&g_video, 0x210, g_assets.mech_frames[f], 16);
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
        for (int i = 0; i < HZ_ORDER_ICON_BYTES; i++) {
            blank = blank && g_assets.order_icons[o][i] == 0;
        }
        if (blank != (n == 0)) {
            printf("order %d: %s\n", o, blank ? "blank, with a picture"
                                              : "an icon with no picture");
            g_bad++;
        }
        if (n != 0) {
            video_load_tiles(&g_video, 0x6A1, g_assets.order_icons[o], 4);
            cells(HZ_ART_ICON + n - 1, 0x6A1, 2, 1);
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
    memcpy(g->anim_tiles, m->anim, sizeof g->anim_tiles);
    memcpy(g->map_tiles, m->tiles, sizeof g->map_tiles);
    video_load_tiles(v, 0, g->map_tiles, HZ_BLOCKS);
    map_init_anim_tiles(g);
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

/* The view held to its tiles: every pixel they draw its block's. */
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
    g_views++;
    if ((!ok || other != 0) && g_bad++ < 20) {
        printf("map %d, blocks %d on, step %d: %s\n", n,
               k * VIEW_ROWS * VIEW_COLS, step,
               ok ? "pixels no block's picture gave"
                  : (c.why != NULL) ? c.why : "a colour differs");
    }
}

/* A step of what moves, as a frame of the game makes it. */
static void map_step(void)
{
    map_anim_tiles_update(&g_game);
    map_anim_tiles_upload(&g_game);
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

    static u8 solid[16 * 32];
    memset(solid, 0x55, sizeof solid);
    map_set_up(n);
    video_load_tiles(&g_video, UNDER_TILE, solid, 16);
    video_sprites_begin(&g_video);
    for (int i = 0; i < VIEW_COLS * VIEW_ROWS; i++) {
        const Sprite u = {
            .x = (s16)(i % VIEW_COLS * 32),
            .y = (s16)(VIEW_TOP + i / VIEW_COLS * 32),
            .tile = UNDER_TILE, .w = 4, .h = 4, .pal = UNDER_LINE
        };
        ok = ok && video_sprite_push(&g_video, &u);
    }
    video_sprites_game(&g_video);
    for (int step = 1; ok && step <= 3; step++) {
        map_step();
        for (int k = 0; k < VIEWS; k++) {
            view_draw(k);
            video_compose_pictures(&g_video, g_idx, &g_pics);
            video_frame_colour(&g_video, g_idx, &g_pics, NULL, g_rgb);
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

/* The sprite tiles that draw something and no picture covers, as runs. */
static void left(void)
{
    printf("tiles with no picture yet:");
    int from = -1;
    for (int t = 0; t <= HZ_MASK_TILES; t++) {
        bool open = false;
        for (int r = 0; t < HZ_MASK_TILES && r < 8; r++) {
            open = open || (!g_covered[t] && g_assets.tile_rows[t][r] != 0);
        }
        if (open && from < 0) {
            from = t;
        } else if (!open && from >= 0) {
            printf(" $%X", HZ_MASK_FIRST + from);
            if (t - 1 > from) {
                printf("-$%X", HZ_MASK_FIRST + t - 1);
            }
            from = -1;
        }
    }
    printf("\n");
}

int main(int argc, char **argv)
{
    if (!hz_assets_load(&g_assets, (argc > 1) ? argv[1] : "assets")) {
        return 1;
    }
    set_up();
    sprites();
    menu();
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
    printf("artcheck: %d frames in %d drawings, %s; %d painted over, %s\n",
           HZ_ART_FRAMES, g_shown,
           (g_bad == 0 && missing == 0) ? "each as its tiles" : "SOME DIFFER",
           g_painted, (g_bad == 0) ? "each as painted" : "or this");
    return g_bad != 0 || missing != 0;
}
