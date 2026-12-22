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
    printf("artcheck: %d frames in %d drawings, %s; %d painted over, %s\n",
           HZ_ART_FRAMES, g_shown,
           (g_bad == 0 && missing == 0) ? "each as its tiles" : "SOME DIFFER",
           g_painted, (g_bad == 0) ? "each as painted" : "or this");
    return g_bad != 0 || missing != 0;
}
