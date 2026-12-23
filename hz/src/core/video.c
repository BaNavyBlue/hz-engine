#include "video.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* (Half B of step 1, docs/hackable.md) The layer's own store and its
 * compositor: what video.h says the game can ask for, kept as asked, and
 * the frame worked out from it. Nothing here is the VDP's: the checks
 * against the original see the cartridge's VRAM through a watcher
 * (tools/video_vdp.c), which the game never sets. */

/* What each layout puts where: the backdrop's colour, and the window
 * layer's place (shown instead of layer A). */
static int backdrop(const Video *v)
{
    return v->layout == VIDEO_MENUS ? 0 : 32;
}

static bool in_window(const Video *v, int x, int y)
{
    switch (v->layout) {
    case VIDEO_MENUS:
        return true;
    case VIDEO_GAME_SPLIT:
        return y < VIDEO_HUD_LINES || x >= VIDEO_SPLIT_COLS * TILE_W;
    default:
        return y < VIDEO_HUD_LINES;
    }
}

Cell cell_from_word(u16 w)
{
    Cell c;
    c.tile = (u16)(w & 0x07FF);
    c.flip_h = (w >> 11) & 1;
    c.flip_v = (w >> 12) & 1;
    c.pal = (w >> 13) & 3;
    c.prio = (w >> 15) & 1;
    return c;
}

u16 cell_word(Cell c)
{
    return (u16)((c.tile & 0x07FF) | (c.flip_h << 11) | (c.flip_v << 12)
                 | (c.pal << 13) | (c.prio << 15));
}

static void tell(const Video *v, const VideoChange *c)
{
    if (v->watch != NULL && v->watch->changed != NULL) {
        v->watch->changed(v->watch->user, v, c);
    }
}

void video_init(Video *v)
{
    Sprite *sprite = v->sprite;
    int sprite_cap = v->sprite_cap;
    Sprite *behind = v->behind;
    u32 cap = v->behind_cap;
    memset(v, 0, sizeof *v);
    v->sprite = sprite;
    v->sprite_cap = sprite_cap;
    v->behind = behind;
    v->behind_cap = cap;
    v->layout = VIDEO_GAME_SPLIT;
    v->back_at = -1;
}

void video_watch(Video *v, const VideoWatch *w)
{
    v->watch = w;
}

static void sprites_clear(Video *v)
{
    v->sprite_count = 0;
    v->game_at = 0;
    v->held = false;
    v->back_at = -1;
    v->behind_count = 0;
    v->divider = false;
}

void video_start_game(Video *v, bool split)
{
    v->layout = split ? VIDEO_GAME_SPLIT : VIDEO_GAME_WIDE;
    v->display = false;
    memset(v->tiles, 0, sizeof v->tiles);
    memset(v->cells, 0, sizeof v->cells);
    memset(v->scroll_x, 0, sizeof v->scroll_x);
    memset(v->scroll_y, 0, sizeof v->scroll_y);
    memset(v->colours, 0, sizeof v->colours);
    memset(v->shades, 0, sizeof v->shades);     /* black, as loaded */
    sprites_clear(v);
    video_pictures_clear(v);                    /* (session 87) */
    video_blocks(v, NULL);                      /* (session 91) */
    memset(v->sheet_at, 0, sizeof v->sheet_at); /* (session 92) */
    u32 stamp = ++v->stamp;                     /* every tile written */
    for (int t = 0; t < VIDEO_TILES; t++) {
        v->tile_stamp[t] = stamp;
    }
    tell(v, &(VideoChange){ .what = VIDEO_DID_START_GAME, .flag = split });
}

void video_start_menus(Video *v)
{
    v->layout = VIDEO_MENUS;
    v->display = false;
    sprites_clear(v);
    video_blocks(v, NULL);                      /* (session 91) */
    tell(v, &(VideoChange){ .what = VIDEO_DID_START_MENUS });
}

void video_display(Video *v, bool on)
{
    v->display = on;
    tell(v, &(VideoChange){ .what = VIDEO_DID_DISPLAY, .flag = on });
}

/* (Session 87) Tile `t` changed now: a picture bound before no longer
 * stands for it (VideoPicture). (Session 90) Written again as it was, it
 * still does: both views' order menus write the repair truck's tiles. */
static void tile_written(Video *v, u32 t, u32 stamp)
{
    v->tile_stamp[t & (VIDEO_TILES - 1)] = stamp;
}

void video_load_tiles(Video *v, u16 first, const u8 *packed, u32 count)
{
    u32 stamp = ++v->stamp;
    for (u32 i = 0; i < count; i++) {
        u8 *tile = v->tiles[(first + i) & (VIDEO_TILES - 1)];
        if (memcmp(tile, packed + i * TILE_BYTES, TILE_BYTES) == 0) {
            continue;
        }
        memcpy(tile, packed + i * TILE_BYTES, TILE_BYTES);
        tile_written(v, first + i, stamp);
    }
    tell(v, &(VideoChange){ .what = VIDEO_DID_TILES, .first = first,
                            .count = count, .packed = packed });
}

void video_clear_tiles(Video *v, u16 first, u32 count)
{
    u32 stamp = ++v->stamp;
    for (u32 i = 0; i < count; i++) {
        memset(v->tiles[(first + i) & (VIDEO_TILES - 1)], 0, TILE_BYTES);
        tile_written(v, first + i, stamp);
    }
    tell(v, &(VideoChange){ .what = VIDEO_DID_CLEAR_TILES, .first = first,
                            .count = count });
}

void video_copy_tile(Video *v, u16 to, u16 from)
{
    memmove(v->tiles[to & (VIDEO_TILES - 1)],
            v->tiles[from & (VIDEO_TILES - 1)], TILE_BYTES);
    tile_written(v, to, ++v->stamp);
    tell(v, &(VideoChange){ .what = VIDEO_DID_COPY_TILE, .first = to,
                            .from = from });
}

void video_set_word(Video *v, LayerId layer, int col, int row, u16 word)
{
    col &= PLANE_COLS - 1;
    row &= PLANE_ROWS - 1;
    v->cells[layer][row][col] = word;
    v->block_at[layer][row][col] = 0;           /* (session 91) */
    v->sheet_at[layer][row][col] = NULL;        /* (session 92) */
    tell(v, &(VideoChange){ .what = VIDEO_DID_CELL, .layer = layer,
                            .col = col, .row = row, .word = word });
}

/* -- (session 91) the map's blocks ----------------------------------------- */

void video_blocks(Video *v, const BlockSheet *blocks)
{
    v->blocks = blocks;
    v->block_step = 0;
    if (blocks == NULL) {
        memset(v->block_at, 0, sizeof v->block_at);
    }
}

void video_blocks_step(Video *v)
{
    v->block_step++;
}

void video_set_block(Video *v, LayerId layer, int col, int row, u16 word,
                     u16 from)
{
    video_set_word(v, layer, col, row, word);
    v->block_at[layer][row & (PLANE_ROWS - 1)][col & (PLANE_COLS - 1)] =
        (from < BLOCK_COUNT * BLOCK_PLACES) ? (u16)(from + 1) : 0;
}

/* (Session 92) How many parts of 8 x 8 pixels sheet `p` has: 0 for none,
 * or one that gave way (video_set_part). */
static int sheet_parts(const Picture *p)
{
    return (p != NULL && p->entry != NULL)
               ? (p->w / TILE_W) * (p->h / TILE_H) : 0;
}

void video_set_part(Video *v, LayerId layer, int col, int row, u16 word,
                    const Picture *sheet, int part)
{
    video_set_word(v, layer, col, row, word);
    if (part >= 0 && part < sheet_parts(sheet)) {
        col &= PLANE_COLS - 1;
        row &= PLANE_ROWS - 1;
        v->sheet_at[layer][row][col] = sheet;
        v->part_at[layer][row][col] = (u16)part;
    }
}

void video_fill_part(Video *v, LayerId layer, int row, int rows, u16 word,
                     const Picture *sheet, int part)
{
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < PLANE_COLS; c++) {
            video_set_part(v, layer, c, row + r, word, sheet, part);
        }
    }
}

void video_set_tile(Video *v, LayerId layer, int col, int row, Cell cell)
{
    video_set_word(v, layer, col, row, cell_word(cell));
}

Cell video_cell(const Video *v, LayerId layer, int col, int row)
{
    return cell_from_word(
        v->cells[layer][row & (PLANE_ROWS - 1)][col & (PLANE_COLS - 1)]);
}

void video_fill_rows(Video *v, LayerId layer, int row, int rows, Cell cell)
{
    u16 w = cell_word(cell);
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < PLANE_COLS; c++) {
            video_set_word(v, layer, c, row + r, w);
        }
    }
}

void video_fill(Video *v, LayerId layer, Cell cell)
{
    video_fill_rows(v, layer, 0, PLANE_ROWS, cell);
}

void video_scroll(Video *v, LayerId layer, int sx, int sy)
{
    if (layer != LAYER_A && layer != LAYER_B) {
        return;
    }
    v->scroll_x[layer] = (s16)sx;
    v->scroll_y[layer] = (s16)sy;
    tell(v, &(VideoChange){ .what = VIDEO_DID_SCROLL, .layer = layer,
                            .x = sx, .y = sy });
}

void video_set_colour(Video *v, int index, Cram colour)
{
    index &= VIDEO_COLOURS - 1;
    colour &= 0x0EEE;
    v->colours[index] = colour;
    tell(v, &(VideoChange){ .what = VIDEO_DID_COLOUR, .index = index,
                            .colour = colour });
}

void video_set_colours(Video *v, int first, const Cram *colours, int n)
{
    for (int i = 0; i < n; i++) {
        video_set_colour(v, first + i, colours[i]);
    }
}

Cram video_colour(const Video *v, int index)
{
    return v->colours[index & (VIDEO_COLOURS - 1)];
}

/* -- (session 85) the colour path ------------------------------------------ */

Shade shade_load(Cram c)
{
    Shade s;
    memset(&s, 0, sizeof s);
    s.own = cram_to_rgb8(c);
    return s;
}

Shade shade_glow(Cram c)
{
    Shade s = shade_load(c);
    s.glow = true;
    s.lit = true;
    return s;
}

Shade shade_art(const Cram *c)
{
    Shade s = shade_load(*c);
    s.art = c;
    return s;
}

static bool rgb_same(Rgb8 a, Rgb8 b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

bool shade_add(Shade *s, ShadeKind kind, bool first, Rgb8 from)
{
    if (s->count > 0) {
        ShadeStep *last = &s->step[s->count - 1];
        if (last->kind == kind && last->first == first
            && rgb_same(last->from, from) && last->amount < 0xFF) {
            last->amount++;
            return true;
        }
    }
    if (s->count >= SHADE_STEPS) {
        return false;
    }
    ShadeStep *n = &s->step[s->count++];
    n->kind = (u8)kind;
    n->amount = 1;
    n->first = first;
    n->from = from;
    return true;
}

bool shade_add_amount(Shade *s, ShadeKind kind, u8 amount)
{
    if (s->count >= SHADE_STEPS) {
        return false;
    }
    ShadeStep *n = &s->step[s->count++];
    memset(n, 0, sizeof *n);
    n->kind = (u8)kind;
    n->amount = amount;
    return true;
}

/* One channel a level towards `goal`, as the game's palette steps go:
 * never past it, and up never past 7 (SHADE_MAP_IN's overshoot). */
static float toward(float x, float goal, bool cap7)
{
    if (x < goal) {
        float n = (x + 1.0f < goal) ? x + 1.0f : goal;
        if (cap7 && n > 7.0f) {
            n = (x > 7.0f) ? x : 7.0f;
        }
        return n;
    }
    if (x > goal) {
        return (x - 1.0f > goal) ? x - 1.0f : goal;
    }
    return x;
}

static float level_down(float l, float by)
{
    return (l > by) ? l - by : 0.0f;
}

/* One step on one channel at level `l` (the colour so far); `from` is the
 * channel's level in the step's starting colour (SHADE_TOWARD). */
static float step_channel(const ShadeStep *st, float l, float from)
{
    switch (st->kind) {
    case SHADE_DARKEN:
        /* M_PaletteApplyFade takes amount off the channel's nibble (two a
         * level) and drops the low bit: ceil(amount / 2) whole levels. */
        return level_down(l, (float)((st->amount + 1) / 2));
    case SHADE_TOWARD: {
        float x = from;
        for (int i = 0; i < st->amount && x != l; i++) {
            x = toward(x, l, false);
        }
        return x;
    }
    case SHADE_MAP_IN: {
        float x = 0.0f;
        for (int i = 0; i < st->amount; i++) {
            bool over = i < 8 && !(st->first && i >= 2);
            x = toward(x, over ? l + 2.0f : l, true);
        }
        return x;
    }
    case SHADE_MAP_OUT:
        return level_down(l, (float)st->amount);
    default:
        return l;
    }
}

Rgb8 shade_apply(const Shade *s, Rgb8 colour)
{
    /* A glow's colour stands in for the art's; the steps after it still
     * work on it (the SEGA logo's fade out darkens its cycling colours:
     * M_PaletteSetTarget takes them for the target first). */
    if (s->glow) {
        colour = s->own;
    }
    if (s->count == 0) {
        return colour;
    }
    float c[3] = { cram_level(colour.r), cram_level(colour.g),
                   cram_level(colour.b) };
    for (int k = 0; k < s->count; k++) {
        const ShadeStep *st = &s->step[k];
        float from[3] = { cram_level(st->from.r), cram_level(st->from.g),
                          cram_level(st->from.b) };
        for (int ch = 0; ch < 3; ch++) {
            c[ch] = step_channel(st, c[ch], from[ch]);
        }
    }
    Rgb8 out = { cram_level_value(c[0]), cram_level_value(c[1]),
                 cram_level_value(c[2]) };
    return out;
}

Rgb8 shade_colour(const Shade *s)
{
    return shade_apply(s, s->own);
}

void video_load_colours(Video *v, int first, const Cram *colours, int n)
{
    for (int i = 0; i < n; i++) {
        Cram c = (colours != NULL) ? colours[i] : 0;
        video_set_colour(v, first + i, c);
        /* (session 88) the art's, so a picture made with these colours
         * knows them (Picture's `palette`) */
        v->shades[(first + i) & (VIDEO_COLOURS - 1)] =
            (colours != NULL) ? shade_art(&colours[i]) : shade_load(0);
    }
}

void video_glow(Video *v, int index, Cram colour)
{
    video_set_colour(v, index, colour);
    v->shades[index & (VIDEO_COLOURS - 1)] = shade_glow(colour);
}

void video_shades(Video *v, int first, const Shade *shades, int n)
{
    for (int i = 0; i < n; i++) {
        v->shades[(first + i) & (VIDEO_COLOURS - 1)] = shades[i];
    }
}

/* The entry a frame index stands for: the palette's 64 (0 to 63), the Esc
 * screen's 16 (64 to 79), and past them the palette's again, index & 63
 * (as the platforms always took it; nothing draws there). */
static int frame_entry(u8 v)
{
    return (v < OVERLAY_BASE + OVERLAY_COLOURS) ? v : (v & (VIDEO_COLOURS - 1));
}

/* (Session 87) Did a picture give pixel `i` (and not the Esc screen, drawn
 * over the frame after it was composed)? */
static bool picture_pixel(const VideoPictureFrame *pics, const u8 *idx,
                          int i)
{
    return pics != NULL && pics->pic[i] != 0 && idx[i] < VIDEO_COLOURS;
}

typedef struct {                    /* (session 91) the last one worked out */
    bool any, masked;
    int  entry;
    Rgb8 rgb, shown;
} PictureColour;

/* (Session 90) What pixel i, a picture's, shows: its colour through its
 * entry's shade. A colour cycle's glow only where the glow mask names it:
 * stock pictures have no other pixel in such an entry (the colour check),
 * a mod's may. (Session 91) `lut`: what each entry shows (shade_colour). A
 * pixel in its entry's own colour, as every stock one is, shows that; any
 * other's is worked out, once for a run of pixels alike (a view is 60,000
 * of them, and a fade's steps are not free). */
static Rgb8 picture_colour(const Video *v, const u8 *idx,
                           const VideoPictureFrame *pics, int i,
                           const Rgb8 *lut, PictureColour *last)
{
    int entry = idx[i] & (VIDEO_COLOURS - 1);
    const Shade *in = &v->shades[entry];
    Rgb8 rgb = pics->rgb[i];
    if (rgb_same(rgb, in->own)) {
        return lut[entry];
    }
    bool masked = pics->slot[i] != 0;
    if (!last->any || last->entry != entry || last->masked != masked
        || !rgb_same(last->rgb, rgb)) {
        Shade s = *in;
        if (s.lit && !masked) {
            s.glow = false;
        }
        last->any = true;
        last->entry = entry;
        last->masked = masked;
        last->rgb = rgb;
        last->shown = shade_apply(&s, rgb);
    }
    return last->shown;
}

/* (Session 92) Did the Esc screen draw pixel value `idx`? */
static bool overlay_pixel(u8 idx)
{
    return idx >= OVERLAY_BASE && idx < OVERLAY_BASE + OVERLAY_COLOURS;
}

void video_frame_colour(const Video *v, const u8 *idx,
                        const VideoPictureFrame *pics, const Cram *overlay,
                        const Rgb8 *over, Rgb8 *out)
{
    Rgb8 lut[OVERLAY_BASE + OVERLAY_COLOURS];
    for (int i = 0; i < VIDEO_COLOURS; i++) {
        lut[i] = shade_colour(&v->shades[i]);
    }
    for (int i = 0; i < OVERLAY_COLOURS; i++) {
        lut[OVERLAY_BASE + i] = cram_to_rgb8((overlay != NULL) ? overlay[i]
                                                               : 0);
    }
    PictureColour last = { 0 };
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        if (over != NULL && overlay_pixel(idx[i])) {
            out[i] = over[i];                   /* (session 92) */
            continue;
        }
        out[i] = picture_pixel(pics, idx, i)
                     ? picture_colour(v, idx, pics, i, lut, &last)
                     : lut[frame_entry(idx[i])];
    }
}

void video_frame_palette(const u8 *idx, const Cram *cram, const Cram *overlay,
                         Rgb8 *out)
{
    Rgb8 lut[OVERLAY_BASE + OVERLAY_COLOURS];
    for (int i = 0; i < OVERLAY_BASE + OVERLAY_COLOURS; i++) {
        Cram c = 0;
        if (i < VIDEO_COLOURS) {
            c = cram[i];
        } else if (overlay != NULL) {
            c = overlay[i - OVERLAY_BASE];
        }
        lut[i] = cram_to_rgb8(c);
    }
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        out[i] = lut[frame_entry(idx[i])];
    }
}

bool video_draw_palette(void)
{
    static int said = -1;
    if (said < 0) {
        const char *e = getenv("HZ_DRAW");
        said = e != NULL && strcmp(e, "palette") == 0;
    }
    return said != 0;
}

void video_colour_check_begin(VideoColourCheck *c)
{
    memset(c, 0, sizeof *c);
    const char *e = getenv("HZ_COLOUR_CHECK");
    c->on = e != NULL && e[0] != '\0' && e[0] != '0';
}

/* The frame differs at pixel i (entry e): kept when it is the first. */
static bool colour_differs(VideoColourCheck *c, int i, int e, Rgb8 want,
                           Rgb8 got, const char *why)
{
    if (c->differ == 0) {
        c->first_frame = c->frames;
        c->first_pixel = i;
        c->first_entry = e;
        c->want = want;
        c->got = got;
        c->why = why;
    }
    c->differ++;
    return false;
}

bool video_colour_check(const Video *v, const u8 *idx,
                        const VideoPictureFrame *pics, VideoColourCheck *c)
{
    if (!c->on) {
        return true;
    }
    Rgb8 shown[VIDEO_COLOURS];
    Rgb8 want[VIDEO_COLOURS];
    for (int i = 0; i < VIDEO_COLOURS; i++) {
        shown[i] = shade_colour(&v->shades[i]);
        want[i] = cram_to_rgb8(v->colours[i]);
    }
    c->frames++;
    if (pics != NULL && pics->stray != 0) {
        int i = pics->stray_at;
        int e = idx[i] & (VIDEO_COLOURS - 1);
        return colour_differs(c, i, e, want[e], pics->rgb[i],
                              (pics->stray_why != NULL)
                                  ? pics->stray_why
                                  : "a picture and its tile differ on "
                                    "drawing");
    }
    u32 pixels = 0;
    PictureColour last = { 0 };
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        int e = idx[i] & (VIDEO_COLOURS - 1);
        if (!picture_pixel(pics, idx, i)) {
            if (!rgb_same(shown[e], want[e])) {
                return colour_differs(c, i, e, want[e], shown[e], NULL);
            }
            continue;
        }
        pixels++;
        c->sprite_pixels += pics->pic[i] == VIDEO_PIC_SPRITE;
        c->block_pixels += pics->pic[i] == VIDEO_PIC_BLOCK;
        c->part_pixels += pics->pic[i] == VIDEO_PIC_PART;
        const Shade *s = &v->shades[e];
        Rgb8 got = picture_colour(v, idx, pics, i, shown, &last);
        if (!rgb_same(got, want[e])) {
            return colour_differs(c, i, e, want[e], got, "a picture's");
        }
        int slot = pics->slot[i];
        if (slot != 0 && slot != (e & 15)) {
            return colour_differs(c, i, e, want[e], got,
                                  "a glow mask names another colour");
        }
        if (slot == 0 && s->glow && s->lit) {
            return colour_differs(c, i, e, want[e], got,
                                  "an effect lights a pixel its glow mask "
                                  "leaves out");
        }
    }
    c->picture_pixels += pixels;
    c->picture_frames += pixels != 0;
    if (pics != NULL && pics->tiles != 0) {     /* (session 92) */
        if (c->tile_pixels == 0) {
            c->tile_frame = c->frames;
            c->tile = pics->tile;
        }
        c->tile_pixels += pics->tiles;
    }
    return true;
}

bool video_colour_report(VideoColourCheck *c, const char *who)
{
    if (!c->on || c->said) {
        return c->differ == 0;
    }
    c->said = true;
    if (c->differ == 0) {
        fprintf(stderr, "%s: colour check: %llu frames, the colour plane "
                "as the palette's; %llu picture pixels in %llu frames, "
                "%llu of them sprites', %llu the maps', %llu the sheets'; "
                "%llu from tiles",
                who, (unsigned long long)c->frames,
                (unsigned long long)c->picture_pixels,
                (unsigned long long)c->picture_frames,
                (unsigned long long)c->sprite_pixels,
                (unsigned long long)c->block_pixels,
                (unsigned long long)c->part_pixels,
                (unsigned long long)c->tile_pixels);
        if (c->tile_pixels != 0) {
            fprintf(stderr, ", the first tile $%X in frame %llu",
                    (unsigned)c->tile, (unsigned long long)c->tile_frame);
        }
        fprintf(stderr, "\n");
        return true;
    }
    fprintf(stderr, "%s: colour check: %llu of %llu frames differ; the "
            "first, frame %llu, pixel (%d, %d), colour %d: %02X%02X%02X "
            "where the palette's is %02X%02X%02X%s%s\n", who,
            (unsigned long long)c->differ, (unsigned long long)c->frames,
            (unsigned long long)c->first_frame,
            c->first_pixel % SCREEN_W, c->first_pixel / SCREEN_W,
            c->first_entry, c->got.r, c->got.g, c->got.b, c->want.r,
            c->want.g, c->want.b, (c->why != NULL) ? ": " : "",
            (c->why != NULL) ? c->why : "");
    return false;
}

/* -- sprites ------------------------------------------------------------ */

void video_sprites_begin(Video *v)
{
    v->sprite_count = 0;
    v->game_at = 0;
    v->behind_count = 0;
}

bool video_sprite_push(Video *v, const Sprite *s)
{
    if (v->sprite_count >= v->sprite_cap) {
        int cap = v->sprite_cap ? v->sprite_cap * 2 : 512;
        Sprite *b = realloc(v->sprite, (size_t)cap * sizeof *b);
        if (b == NULL) {
            return false;                   /* out of memory: not drawn */
        }
        v->sprite = b;
        v->sprite_cap = cap;
    }
    v->sprite[v->sprite_count++] = *s;
    return true;
}

void video_divider(Video *v, bool on, Cell cell, const Picture *art)
{
    v->divider = on;
    v->divider_cell = cell;
    v->divider_art = art;
}

void video_sprites_game(Video *v)
{
    v->game_at = v->sprite_count;
}

void video_sprites_hold(Video *v, bool held)
{
    v->held = held;
    v->back_at = -1;
}

void video_sprites_back(Video *v, int line)
{
    v->back_at = line;
}

void video_frame_done(Video *v)
{
    if (v->back_at >= 0) {
        v->held = false;
        v->back_at = -1;
    }
}

void video_sprites_behind(Video *v, const Sprite *s, u32 n)
{
    if (n > v->behind_cap) {
        u32 cap = v->behind_cap ? v->behind_cap : 1024;
        while (cap < n) {
            cap *= 2;
        }
        Sprite *b = realloc(v->behind, cap * sizeof *b);
        if (b == NULL) {
            v->behind_count = 0;            /* out of memory: none drawn */
            return;
        }
        v->behind = b;
        v->behind_cap = cap;
    }
    if (n != 0) {
        memcpy(v->behind, s, n * sizeof *s);
    }
    v->behind_count = n;
}

void video_sprite_colours(Video *v, int n, const u8 map[16])
{
    if (n < 1 || n > 15) {
        return;
    }
    if (map == NULL) {
        v->sprite_colours_on &= (u16)~(1u << n);
        return;
    }
    memcpy(v->sprite_colours[n], map, 16);
    v->sprite_colours_on |= (u16)(1u << n);
}

/* -- (session 87) pictures bound over cells --------------------------------- */

void video_pictures_clear(Video *v)
{
    v->picture_count = 0;
}

static void picture_drop(Video *v, int i)
{
    memmove(&v->pictures[i], &v->pictures[i + 1],
            (size_t)(v->picture_count - i - 1) * sizeof v->pictures[0]);
    v->picture_count--;
}

bool video_picture_bind(Video *v, const VideoPicture *b)
{
    const Picture *p = b->picture;
    if (p == NULL || p->entry == NULL || b->across == 0 || b->rows == 0
        || b->across > PLANE_COLS || b->rows > PLANE_ROWS
        || b->across * TILE_W > p->w
        || (b->from_row + b->rows) * TILE_H > p->h
        || (unsigned)b->layer >= LAYER_COUNT || b->shift > 7) {
        return false;
    }
    for (int i = 0; i < v->picture_count; i++) {
        const VideoPicture *o = &v->pictures[i];
        if (o->layer == b->layer && o->col == b->col && o->row == b->row) {
            picture_drop(v, i);
            break;
        }
    }
    if (v->picture_count == VIDEO_PICTURES_MAX) {
        picture_drop(v, 0);
    }
    VideoPicture *n = &v->pictures[v->picture_count++];
    *n = *b;
    n->stamp = ++v->stamp;
    return true;
}

/* Each layer cell's binding (-1: none) as things stand: a later binding
 * over an earlier one wins. */
typedef s8 Bound[LAYER_COUNT][PLANE_ROWS][PLANE_COLS];

static void bound_cells(const Video *v, Bound at)
{
    memset(at, 0xFF, sizeof(Bound));
    for (int b = 0; b < v->picture_count; b++) {
        const VideoPicture *vp = &v->pictures[b];
        for (int r = 0; r < vp->rows; r++) {
            for (int c = 0; c < vp->across; c++) {
                int n = vp->down ? c * vp->rows + r : r * vp->across + c;
                u16 want = (vp->words != NULL) ? vp->words[n]
                                               : (u16)(vp->word + n);
                if (want == VIDEO_PICTURE_NONE) {
                    continue;
                }
                int lc = (vp->col + c) & (PLANE_COLS - 1);
                int lr = (vp->row + r) & (PLANE_ROWS - 1);
                u16 have = v->cells[vp->layer][lr][lc];
                if (((have ^ want) & 0x7FFF) != 0
                    || v->tile_stamp[have & (VIDEO_TILES - 1)] >= vp->stamp) {
                    continue;
                }
                at[vp->layer][lr][lc] = (s8)b;
            }
        }
    }
}

/* (Session 90) The colour of p's palette nearest to `c`, of those `may`
 * has (bit n: colour n); the first of two alike. */
static u8 nearest_entry(const Picture *p, const u8 *c, u16 may)
{
    u8  best = 0;
    int least = 0;
    for (int n = 1; n < 16; n++) {
        if (!((may >> n) & 1)) {
            continue;
        }
        int r = c[0] - p->palette[n].r;
        int g = c[1] - p->palette[n].g;
        int b = c[2] - p->palette[n].b;
        int far = r * r + g * g + b * b;
        if (best == 0 || far < least) {
            best = (u8)n;
            least = far;
        }
        if (least == 0) {
            break;                  /* its own colour */
        }
    }
    return best;
}

bool video_picture_entries(Picture *p)
{
    size_t count = (size_t)p->w * (size_t)p->h;
    free(p->entry);
    p->entry = calloc(count, 1);
    if (p->entry == NULL) {
        return false;
    }
    u16 masks = p->team_colours;            /* the masks' colours */
    for (size_t i = 0; i < count; i++) {
        masks = (u16)(masks | (p->team != NULL ? 1u << p->team[i] : 0u)
                            | (p->slots != NULL ? 1u << p->slots[i] : 0u));
    }
    u16 may = (u16)(~masks & 0xFFFE);
    if (may == 0) {
        may = 0xFFFE;
    }
    struct {                                /* colours worked out before */
        u8 rgb[3];
        u8 entry;                           /* 0: none yet */
    } known[64];
    memset(known, 0, sizeof known);
    for (size_t i = 0; i < count; i++) {
        const u8 *q = p->rgba + i * 4;
        if (q[3] == 0) {
            continue;
        }
        u8 named = (p->team != NULL) ? p->team[i] : 0;
        if (named == 0 && p->slots != NULL) {
            named = p->slots[i];
        }
        if (named == 0) {
            int k = ((q[0] >> 2) ^ (q[1] >> 1) ^ q[2]) & 63;
            if (known[k].entry == 0 || memcmp(known[k].rgb, q, 3) != 0) {
                memcpy(known[k].rgb, q, 3);
                known[k].entry = nearest_entry(p, q, may);
            }
            named = known[k].entry;
        }
        /* (session 91) no mask's, and painted in its entry's own colour */
        bool plain = (p->team == NULL || p->team[i] == 0)
                  && (p->slots == NULL || p->slots[i] == 0)
                  && memcmp(&p->palette[named], q, 3) == 0;
        p->entry[i] = (u8)(named | (plain ? PICTURE_PLAIN : 0));
    }
    return true;
}

/* -- the compositor ----------------------------------------------------- */

/* A pixel of a layer or of the sprites: its index (0: nothing) and
 * priority; (session 87) the picture that gave its colour (binding + 1,
 * 0: none), that colour and its glow mask's there, and whether the
 * picture and the tile disagreed on drawing it. */
typedef struct {
    u8   idx;
    bool prio;
    u8   pic;
    u8   slot;
    bool stray;
    Rgb8 rgb;
    const char *why;    /* (session 89) a stray's kind; NULL: the drawing */
    u16  tile;          /* (session 92) its tile, where no picture gave it */
} Px;

/* (Session 89) A stray pixel of a picture: kept with its kind. */
static void picture_stray(Px *out, const char *why)
{
    if (!out->stray) {
        out->why = why;
    }
    out->stray = true;
}

/* (Session 90) Pixel `at` of picture `p` (-1: outside it), drawn in palette
 * line `pal` by `pic` (a binding + 1, VIDEO_PIC_SPRITE), where its tile's
 * colour is `n`: what is drawn there and its entry are the picture's
 * (`entry`). Its colour: the picture's own while the entry holds, from the
 * assets, the colour the picture was made with there, else the entry's
 * (shade_apply of the shade's own colour) -- but where the picture is drawn
 * in more than one line (`any_line`: every sprite and, session 92, a
 * sheet's parts and the order menu's radar), a pixel painted in a colour
 * its palette doesn't have shows it whatever the entry holds (a mod's: the
 * radar's marks are drawn in each map's own line 0, a font's letters in two
 * or three lines); where its team mask names a side's colour, the entry's
 * in the line it is drawn in. The tile is the reference (until
 * docs/hackable.md's piece 7): a stray where the two differ. */
static void art_px(const Video *v, const Picture *p, long at, u8 pal, u8 n,
                   u8 pic, bool any_line, Px *out)
{
    u8 e = (at >= 0) ? p->entry[at] : 0;
    if (e == (n | PICTURE_PLAIN)) {
        /* (Session 91) As its tile, in its entry's colour: nearly every
         * pixel there is, and what the rest of this comes to for it. */
        out->idx = (u8)(pal * 16 + n);
        out->pic = pic;
        out->rgb = v->shades[out->idx & (VIDEO_COLOURS - 1)].own;
        return;
    }
    e &= 0x0F;
    u8 team = (e != 0 && p->team != NULL) ? p->team[at] : 0;
    u8 slot = (e != 0 && p->slots != NULL) ? p->slots[at] : 0;
    if (e != n && e != 0 && n != 0 && team == 0 && slot == 0
        && !((p->team_colours >> n) & 1)
        && rgb_same(p->palette[e], p->palette[n])) {
        e = n;                      /* two entries of one colour */
    }
    if (e != n) {
        picture_stray(out, (e == 0 || n == 0) ? NULL
                           : (team != 0)
                               ? "a team mask names another colour"
                           : ((p->team_colours >> n) & 1)
                               ? "a side's colour its team mask leaves out"
                               : "a picture's pixel is another colour than "
                                 "its tile's");
    }
    out->idx = e ? (u8)(pal * 16 + e) : 0;
    if (e == 0) {
        return;
    }
    const Shade *s = &v->shades[(pal * 16 + e) & (VIDEO_COLOURS - 1)];
    const u8 *q = p->rgba + at * 4;
    Rgb8 painted = { q[0], q[1], q[2] };
    bool own = s->art != NULL && rgb_same(s->own, p->palette[e]);
    if (any_line && slot == 0 && !rgb_same(painted, p->palette[e])) {
        own = s->art != NULL || s->lit;
    }
    own = own && team == 0;
    out->pic = pic;
    out->rgb = own ? painted : s->own;
    out->slot = slot;
}

/* (Session 92) The dot of binding `vp` over its pixel (x, y), whose tile's
 * colour there is `n`; false: no dot there. */
static bool dot_px(const Video *v, const VideoPicture *vp, int x, int y,
                   u8 pal, u8 n, Px *out)
{
    int col = x / VIDEO_DOT;
    int row = y / VIDEO_DOT;
    if (vp->dot == NULL || col >= VIDEO_DOT_COLS || row >= VIDEO_DOT_ROWS
        || vp->dots[row][col] == 0) {
        return false;
    }
    const Picture *p = &vp->dot[vp->dots[row][col] - 1];
    if (p->entry == NULL) {
        return false;
    }
    art_px(v, p, (long)(y % VIDEO_DOT) * p->w + x % VIDEO_DOT, pal, n,
           VIDEO_PIC_PART, true, out);
    return true;
}

/* (Session 87) Pixel (px, py) of the layer cell `c` that binding `b`
 * stands for, whose tile's colour there is `n`. */
static void picture_px(const Video *v, int b, Cell c, int px, int py, u8 n,
                       Px *out)
{
    const VideoPicture *vp = &v->pictures[b];
    int cc = ((px >> 3) - vp->col) & (PLANE_COLS - 1);
    int cr = ((py >> 3) - vp->row) & (PLANE_ROWS - 1);
    int ty = c.flip_v ? 7 - (py & 7) : (py & 7);    /* the tile's row */
    int sy = ty - vp->shift;                        /* its picture row */
    int x = cc * TILE_W + (px & 7);
    if (dot_px(v, vp, x, cr * TILE_H + (py & 7), c.pal, n, out)) {
        return;
    }
    int y = (vp->from_row + cr) * TILE_H + (c.flip_v ? 7 - sy : sy);
    art_px(v, vp->picture, (sy >= 0) ? (long)y * vp->picture->w + x : -1,
           c.pal, n, (u8)(b + 1), vp->any_line, out);
    const Shade *s = &v->shades[out->idx & (VIDEO_COLOURS - 1)];
    if (vp->any_line && out->pic != 0 && out->slot == 0 && s->lit
        && rgb_same(out->rgb, s->own)) {
        out->slot = out->idx & 0x0F;    /* (session 92) as its line's entry,
                                           a colour cycle's too: no mask */
    }
}

/* Pixel (tx, ty) of tile `tile`: 0..15. */
static u8 tile_px(const Video *v, u32 tile, int tx, int ty)
{
    u8 b = v->tiles[tile & (VIDEO_TILES - 1)][ty * 4 + (tx >> 1)];
    return (tx & 1) ? (u8)(b & 0x0F) : (u8)(b >> 4);
}

/* (Session 91) Pixel (px, py) of the layer cell `c`, place `from` (block *
 * BLOCK_PLACES + place) of the map's blocks, whose tile's colour there is
 * `n`: the block sheet's, or the picture its moving piece shows at this
 * step; over the units where the sheet's `over` says so. */
static void block_px(const Video *v, u16 from, Cell c, int px, int py, u8 n,
                     Px *out)
{
    const BlockSheet *s = v->blocks;
    int block = from / BLOCK_PLACES;
    int place = from % BLOCK_PLACES;
    int x = (block % BLOCK_ACROSS) * BLOCK_SIZE + (place & 3) * TILE_W
          + (px & 7);
    int y = (block / BLOCK_ACROSS) * BLOCK_SIZE + (place >> 2) * TILE_H
          + (py & 7);
    long at = (long)y * s->blocks.w + x;
    bool over = s->over != NULL && s->over[at] != 0;
    u16 moves = s->moves[from];
    if (moves == 0) {
        art_px(v, &s->blocks, at, c.pal, n, VIDEO_PIC_BLOCK, false, out);
    } else {
        const AnimPiece *p = &s->piece[(moves & BLOCK_MOVES_PIECE) - 1];
        /* The first step shows each piece as it lies: a step counts from
         * the second on. */
        u32 step = (v->block_step == 0) ? 0
                                        : (v->block_step - 1) % p->steps;
        int k = p->picture[step];
        int ax = (moves & BLOCK_MOVES_H) ? 7 - (px & 7) : (px & 7);
        int ay = (moves & BLOCK_MOVES_V) ? 7 - (py & 7) : (py & 7);
        art_px(v, &s->anim,
               (long)((k / ANIM_ACROSS) * TILE_H + ay) * s->anim.w
                   + (k % ANIM_ACROSS) * TILE_W + ax,
               c.pal, n, VIDEO_PIC_BLOCK, false, out);
    }
    if (out->idx != 0 && over != out->prio) {
        picture_stray(out, "a block is over the units where its tile is "
                           "under them, or under where it is over");
    }
    out->prio = over;
}

/* (Session 92) Pixel (px, py) of the layer cell `c`, part `part` of `sheet`,
 * whose tile's colour there is `n`. */
static void part_px(const Video *v, const Picture *sheet, int part, Cell c,
                    int px, int py, u8 n, Px *out)
{
    int across = sheet->w / TILE_W;
    long x = (part % across) * TILE_W + (px & 7);
    long y = (part / across) * TILE_H + (py & 7);
    art_px(v, sheet, y * sheet->w + x, c.pal, n, VIDEO_PIC_PART, true, out);
}

/* A layer's pixel (px, py) in its own 512 x 256; (session 87) its
 * picture's where `bound` binds its cell to one; (session 91) its block's
 * where it is a map cell; (session 92) its sheet's where it names a part
 * of one (written since any binding there). */
static Px layer_px(const Video *v, const Bound *bound, LayerId layer, int px,
                   int py)
{
    Cell c = cell_from_word(v->cells[layer][py >> 3][px >> 3]);
    int tx = px & 7;
    int ty = py & 7;
    if (c.flip_h) {
        tx = 7 - tx;
    }
    if (c.flip_v) {
        ty = 7 - ty;
    }
    u8 n = tile_px(v, c.tile, tx, ty);
    Px out;
    memset(&out, 0, sizeof out);
    out.idx = n ? (u8)(c.pal * 16 + n) : 0;
    out.prio = c.prio;
    out.tile = c.tile;
    const Picture *sheet = v->sheet_at[layer][py >> 3][px >> 3];
    if (sheet != NULL) {
        part_px(v, sheet, v->part_at[layer][py >> 3][px >> 3], c, px, py, n,
                &out);
        return out;
    }
    if (bound != NULL) {
        int b = (*bound)[layer][py >> 3][px >> 3];
        if (b >= 0) {
            picture_px(v, b, c, px, py, n, &out);
            return out;
        }
    }
    u16 from = v->block_at[layer][py >> 3][px >> 3];
    if (from != 0 && v->blocks != NULL) {
        block_px(v, (u16)(from - 1), c, px, py, n, &out);
    }
    return out;
}

static Px scrolled_px(const Video *v, const Bound *bound, LayerId layer,
                      int x, int y)
{
    return layer_px(v, bound, layer,
                    (x + v->scroll_x[layer]) & (PLANE_COLS * 8 - 1),
                    (y + v->scroll_y[layer]) & (PLANE_ROWS * 8 - 1));
}

/* (Session 89) The sprite's picture (Sprite's `art`) at its pixel (sx,
 * sy), flipped as the sprite is, whose tile's colour is `n`. */
static void sprite_art_px(const Video *v, const Sprite *s, int sx, int sy,
                          u8 n, Px *out)
{
    const Picture *p = s->art;
    int x = s->art_col * TILE_W + sx;
    int y = s->art_row * TILE_H + sy;
    art_px(v, p, (x < p->w && y < p->h) ? (long)y * p->w + x : -1, s->pal,
           n, VIDEO_PIC_SPRITE, true, out);
}

/* One sprite's pixels on line y (`sy` lines into it), the first `draw` of
 * its columns, where no sprite before it has put one. (Session 89) A
 * sprite with a picture is drawn from it, (session 90) its shape too; one
 * through a colour table from a picture that has the table's colours (its
 * tiles' alone while the table is off). */
static void sprite_line(const Video *v, Px spr[SCREEN_W], const Sprite *s,
                        int sy, int draw)
{
    int wpx = s->w * TILE_W;
    const u8 *map = (s->colours != 0
                     && ((v->sprite_colours_on >> s->colours) & 1))
                        ? v->sprite_colours[s->colours] : NULL;
    bool art = s->art != NULL && s->art->entry != NULL
            && (s->colours == 0 || map != NULL);
    if (s->flip_v) {
        sy = s->h * TILE_H - 1 - sy;
    }
    for (int dx = 0; dx < draw; dx++) {
        int x = s->x + dx;
        if (x < 0 || x >= SCREEN_W || spr[x].idx != 0) {
            continue;
        }
        int sx = s->flip_h ? wpx - 1 - dx : dx;
        u32 tile = (u32)s->tile + (u32)(sx >> 3) * s->h + (u32)(sy >> 3);
        u8 c = tile_px(v, tile, sx & 7, sy & 7);
        if (c && map != NULL) {
            c = map[c];
        }
        if (art) {                          /* (session 90) its shape too */
            sprite_art_px(v, s, sx, sy, c, &spr[x]);
        } else if (c) {
            spr[x].idx = (u8)(s->pal * 16 + c);
            spr[x].tile = (u16)tile;
        }
        if (spr[x].idx != 0) {
            spr[x].prio = s->prio;
        }
    }
}

static bool on_line(const Sprite *s, int y)
{
    return y >= s->y && y < s->y + s->h * TILE_H;
}

/* The sprites' pixels on line y, first on top: the split game's divider
 * (in front of every sprite, as the cartridge's six, first in its table,
 * were); the list's; then the units behind, where the game's sprites are
 * drawn. Every sprite on the line is drawn. */
static void line_sprites(const Video *v, int y, Px spr[SCREEN_W])
{
    memset(spr, 0, sizeof(Px) * SCREEN_W);

    if (v->divider && v->layout == VIDEO_GAME_SPLIT
        && y >= VIDEO_HUD_LINES) {
        int size = VIDEO_DIVIDER_TILES * TILE_H;
        Sprite d = {
            .x = VIDEO_DIVIDER_X,
            .y = (s16)(y - (y - VIDEO_HUD_LINES) % size),
            .tile = v->divider_cell.tile,
            .w = VIDEO_DIVIDER_TILES, .h = VIDEO_DIVIDER_TILES,
            .pal = v->divider_cell.pal, .prio = 1,
            .flip_h = v->divider_cell.flip_h,
            .flip_v = v->divider_cell.flip_v,
            .art = v->divider_art
        };
        sprite_line(v, spr, &d, y - d.y, d.w * TILE_W);
    }

    bool game = !v->held || (v->back_at >= 0 && y >= v->back_at);
    int  last = game ? v->sprite_count
                     : (v->game_at < v->sprite_count ? v->game_at
                                                     : v->sprite_count);
    for (int i = 0; i < last; i++) {
        const Sprite *s = &v->sprite[i];
        if (on_line(s, y)) {
            sprite_line(v, spr, s, y - s->y, s->w * TILE_W);
        }
    }

    if (!game) {
        return;
    }
    for (u32 i = 0; i < v->behind_count; i++) {
        const Sprite *s = &v->behind[i];
        if (on_line(s, y)) {
            sprite_line(v, spr, s, y - s->y, s->w * TILE_W);
        }
    }
}

void video_compose(const Video *v, u8 *out)
{
    video_compose_pictures(v, out, NULL);
}

void video_compose_pictures(const Video *v, u8 *out, VideoPictureFrame *pics)
{
    Bound bound_cells_now;                  /* (session 87) */
    const Bound *bound = NULL;
    if (pics != NULL) {
        memset(pics->pic, 0, sizeof pics->pic);
        pics->pixels = 0;
        pics->stray = 0;
        pics->stray_at = 0;
        pics->stray_why = NULL;
        pics->tiles = 0;                    /* (session 92) */
        pics->tile = 0;
    }
    if (v->picture_count > 0) {
        bound_cells(v, bound_cells_now);
        bound = (const Bound *)&bound_cells_now;
    }
    u8 back = (u8)backdrop(v);
    for (int y = 0; y < SCREEN_H; y++) {
        u8 *row = out + y * SCREEN_W;
        if (!v->display) {
            memset(row, back, SCREEN_W);
            continue;
        }

        Px spr[SCREEN_W];
        line_sprites(v, y, spr);

        for (int x = 0; x < SCREEN_W; x++) {
            Px a = in_window(v, x, y) ? layer_px(v, bound, LAYER_W, x, y)
                                      : scrolled_px(v, bound, LAYER_A, x, y);
            Px b = scrolled_px(v, bound, LAYER_B, x, y);
            const Px *s = &spr[x];

            /* Back to front: B low, A low, sprites low, B high, A high,
             * sprites high. */
            const Px *win = NULL;
            if (s->idx && s->prio) {
                win = s;
            } else if (a.idx && a.prio) {
                win = &a;
            } else if (b.idx && b.prio) {
                win = &b;
            } else if (s->idx) {
                win = s;
            } else if (a.idx) {
                win = &a;
            } else if (b.idx) {
                win = &b;
            }
            row[x] = (win != NULL) ? win->idx : back;
            if (pics == NULL) {
                continue;
            }
            int i = y * SCREEN_W + x;
            if ((a.stray || b.stray || s->stray) && pics->stray++ == 0) {
                pics->stray_at = i;
                pics->stray_why = s->stray ? s->why
                                : a.stray  ? a.why : b.why;
            }
            if (win != NULL && win->pic != 0) {
                pics->pic[i] = win->pic;
                pics->rgb[i] = win->rgb;
                pics->slot[i] = win->slot;
                pics->pixels++;
            } else if (win != NULL && pics->tiles++ == 0) {
                pics->tile = win->tile;     /* (session 92) */
            }
        }
    }
}
