#include "old_tiles.h"

#include "../src/core/hz_file.h"
#include "../src/core/json.h"
#include "../src/core/png.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* old_tiles.h says what this is for. The loaders are the ones the game had
 * (src/game/assets.c, until session 95), the moving tiles its anim.c's and
 * load.c's. */

#define PATH_MAX_LEN 1024

static bool fail(const char *path, const char *fmt, ...)
{
    va_list ap;
    fprintf(stderr, "old tiles: %s: ", path);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    return false;
}

static void join(char *out, const char *dir, const char *name)
{
    snprintf(out, PATH_MAX_LEN, "%s/%s", dir, name);
}

/* -- the sheets ------------------------------------------------------------ */

/* Pixel (x, y) of an image, checked against its size and the 16 colours
 * a tile can use. */
static bool pixel(const PngImage *img, int x, int y, u8 *out)
{
    if (x < 0 || y < 0 || x >= img->width || y >= img->height) {
        return false;
    }
    u8 v = img->px[(size_t)y * (size_t)img->width + (size_t)x];
    if (v > 15) {
        return false;
    }
    *out = v;
    return true;
}

/* The 8 x 8 pixels at (x, y) as a tile: 32 bytes, rows top to bottom,
 * two pixels a byte, the left one in the high nibble. */
static bool pack_tile(const PngImage *img, int x, int y, u8 *tile)
{
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c += 2) {
            u8 hi;
            u8 lo;
            if (!pixel(img, x + c, y + r, &hi)
                || !pixel(img, x + c + 1, y + r, &lo)) {
                return false;
            }
            *tile++ = (u8)((hi << 4) | lo);
        }
    }
    return true;
}

/* A plain tile sheet: `count` tiles, row-major, as many across as the
 * image is wide. */
static bool load_tile_sheet(const char *path, u8 *out, int count)
{
    PngImage img;
    if (!png_load_indexed(&img, path)) {
        return fail(path, "can't be read as an indexed PNG");
    }
    int across = img.width / 8;
    bool ok = across > 0;
    for (int t = 0; ok && t < count; t++) {
        ok = pack_tile(&img, (t % across) * 8, (t / across) * 8,
                       out + t * 32);
        if (!ok) {
            fail(path, "tile %d is outside the image or uses a colour "
                       "past 15", t);
        }
    }
    png_free(&img);
    if (across == 0) {
        return fail(path, "is narrower than a tile");
    }
    return ok;
}

/* A picture a nametable draws from consecutive tiles: exactly `across` x
 * `rows` tiles, in reading order; its PNG palette's first 16 colours are
 * its CRAM line. */
static bool load_picture(const char *path, u8 *out, int across, int rows,
                         u16 palette[16])
{
    PngImage img;
    if (!png_load_indexed(&img, path)) {
        return fail(path, "can't be read as an indexed PNG");
    }
    bool ok = img.width == across * 8 && img.height == rows * 8;
    if (!ok) {
        fail(path, "should be %d x %d pixels", across * 8, rows * 8);
    } else if (img.pal_count < 16) {
        ok = fail(path, "needs 16 colours in its palette");
    }
    for (int i = 0; ok && i < 16; i++) {
        palette[i] = cram_from_rgb(img.pal[i]);
    }
    for (int t = 0; ok && t < across * rows; t++) {
        ok = pack_tile(&img, (t % across) * 8, (t / across) * 8, out + t * 32);
        if (!ok) {
            fail(path, "tile %d uses a colour past 15", t);
        }
    }
    png_free(&img);
    return ok;
}

/* A number, or a string of hex digits after '$'. */
static bool json_number(const JsonValue *v, long *out)
{
    if (v == NULL) {
        return false;
    }
    if (v->type == JSON_NUMBER) {
        *out = (long)v->number;
        return (double)*out == v->number;
    }
    if (v->type == JSON_STRING && v->string[0] == '$' && v->string[1]) {
        char *end = NULL;
        *out = strtol(v->string + 1, &end, 16);
        return *end == '\0';
    }
    return false;
}

/* Member `key` of `obj` as a number in [lo, hi]; says where it failed. */
static bool field(const char *path, const char *where, const JsonValue *obj,
                  const char *key, long lo, long hi, long *out)
{
    const JsonValue *v = json_get(obj, key);
    if (json_number(v, out) && *out >= lo && *out <= hi) {
        return true;
    }
    if (v != NULL && v->type == JSON_STRING) {
        return fail(path, "%s: \"%s\" should be from $%lX to $%lX", where,
                    key, lo, hi);
    }
    return fail(path, "%s: \"%s\" should be a number from %ld to %ld", where,
                key, lo, hi);
}

/* A sprite sheet: the PNG named by the JSON beside it, and the JSON's
 * groups, each `count` pictures of w x h tiles, `across` a row from
 * (x, y). A picture's tiles run down each column in turn, as the VDP
 * reads a sprite's, unless the group's order is "rows". Every tile of the
 * sheet's range must come from exactly one group. */
static bool load_sprite_sheet(const char *dir, const char *name, u8 *out,
                              long first, long count)
{
    char path[PATH_MAX_LEN];
    char json_name[64];
    snprintf(json_name, sizeof json_name, "%s.json", name);
    join(path, dir, json_name);
    JsonValue *sheet = json_parse_file(path);
    if (sheet == NULL) {
        return fail(path, "can't be read as JSON");
    }

    long v = 0;
    bool ok = field(path, "sheet", sheet, "first_tile", first, first, &v)
           && field(path, "sheet", sheet, "tiles", count, count, &v);
    const char *image = json_str(sheet, "image", NULL);
    const JsonValue *groups = json_get(sheet, "groups");
    if (ok && (image == NULL || groups == NULL
               || groups->type != JSON_ARRAY)) {
        ok = fail(path, "needs \"image\" and \"groups\"");
    }

    PngImage img;
    memset(&img, 0, sizeof img);
    char png_path[PATH_MAX_LEN];
    if (ok) {
        join(png_path, dir, image);
        ok = png_load_indexed(&img, png_path);
        if (!ok) {
            fail(png_path, "can't be read as an indexed PNG");
        }
    }

    u8 *seen = calloc((size_t)count, 1);
    ok = ok && seen != NULL;
    for (int g = 0; ok && g < json_length(groups); g++) {
        const JsonValue *grp = json_at(groups, g);
        char where[32];
        snprintf(where, sizeof where, "groups[%d]", g);
        long tile, w, h, n, across, x, y;
        ok = field(path, where, grp, "tile", first, first + count - 1, &tile)
          && field(path, where, grp, "w", 1, 64, &w)
          && field(path, where, grp, "h", 1, 64, &h)
          && field(path, where, grp, "count", 1, count, &n)
          && field(path, where, grp, "across", 1, n, &across)
          && field(path, where, grp, "x", 0, 1 << 16, &x)
          && field(path, where, grp, "y", 0, 1 << 16, &y);
        bool rows = strcmp(json_str(grp, "order", "columns"), "rows") == 0;
        if (ok && tile + n * w * h > first + count) {
            ok = fail(path, "%s runs past tile $%lX", where,
                      first + count - 1);
        }
        for (long i = 0; ok && i < n; i++) {
            long fx = x + (i % across) * w * 8;
            long fy = y + (i / across) * h * 8;
            for (long k = 0; ok && k < w * h; k++) {
                long t = tile + i * w * h + k - first;
                long tx = rows ? k % w : k / h;
                long ty = rows ? k / w : k % h;
                if (seen[t]) {
                    ok = fail(path, "%s: tile $%lX is in two groups", where,
                              t + first);
                    break;
                }
                seen[t] = 1;
                ok = pack_tile(&img, (int)(fx + tx * 8), (int)(fy + ty * 8),
                               out + t * 32);
                if (!ok) {
                    fail(png_path, "%s, tile $%lX: outside the image or a "
                                   "colour past 15", where, t + first);
                }
            }
        }
    }
    for (long t = 0; ok && t < count; t++) {
        if (!seen[t]) {
            ok = fail(path, "no group has tile $%lX", t + first);
        }
    }
    free(seen);
    png_free(&img);
    json_free(sheet);
    return ok;
}

/* Lines of hex words: `rows` data lines of `cols` words each; blank lines
 * and anything after '#' ignored. */
static bool load_hex_rows(const char *path, u16 *out, int rows, int cols)
{
    char *text = (char *)hz_file_read(path, NULL);
    if (text == NULL) {
        return fail(path, "can't be read");
    }
    int row = 0;
    int line_no = 0;
    bool ok = true;
    for (char *line = text; ok && line != NULL; ) {
        char *next = strchr(line, '\n');
        if (next != NULL) {
            *next++ = '\0';
        }
        line_no++;
        char *hash = strchr(line, '#');
        if (hash != NULL) {
            *hash = '\0';
        }
        char *p = line;
        while (*p == ' ' || *p == '\t' || *p == '\r') {
            p++;
        }
        if (*p != '\0') {
            if (row == rows) {
                ok = fail(path, "line %d: more than %d rows", line_no, rows);
                break;
            }
            for (int c = 0; ok && c < cols; c++) {
                char *end = NULL;
                unsigned long v = strtoul(p, &end, 16);
                if (end == p || v > 0xFFFF) {
                    ok = fail(path, "line %d: needs %d hex words", line_no,
                              cols);
                }
                out[row * cols + c] = (u16)v;
                p = end;
            }
            while (ok && (*p == ' ' || *p == '\t' || *p == '\r')) {
                p++;
            }
            if (ok && *p != '\0') {
                ok = fail(path, "line %d: more than %d words", line_no,
                          cols);
            }
            row++;
        }
        line = next;
    }
    free(text);
    if (ok && row != rows) {
        ok = fail(path, "has %d rows, needs %d", row, rows);
    }
    return ok;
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

static bool load_maps(OldTiles *o, const char *dir)
{
    bool ok = true;
    for (int n = 0; ok && n < HZ_MAPS; n++) {
        char folder[PATH_MAX_LEN - 16];
        char path[PATH_MAX_LEN];
        snprintf(folder, sizeof folder, "%s/maps/%s", dir, hz_map_folder(n));
        join(path, folder, "tiles.png");
        ok = load_tile_sheet(path, o->map_tiles[n], HZ_BLOCKS);
        join(path, folder, "anim.txt");
        ok = ok && load_hex_rows(path, &o->map_anim[n][0][0],
                                 OLD_ANIM_RECORDS, 16);
        join(path, folder, "radar.png");
        ok = ok && load_tile_sheet(path, o->map_radar[n],
                                   HZ_RADAR_IMAGE / OLD_TILE);
    }
    return ok;
}

static bool load_screens(OldTiles *o, const char *dir)
{
    const struct {              /* pictures of tiles in reading order */
        const char *file;
        u8  *out;
        int  across, rows;
        u16 *line;
    } PICTURES[] = {
        { "title/tank_photo.png", o->title_photo, 40, 28,
          o->title_photo_line },
        { "title/tank_photo2.png", o->winner_photo, 40, 28,
          o->winner_photo_line },
        { "ending/still_life.png", o->picture[0], 40, 28,
          o->picture_line[0] },
        { "ending/grave.png", o->picture[1], 40, 28, o->picture_line[1] },
        { "ending/forest.png", o->forest, 40, 28, o->forest_line },
        { "ending/ende.png", o->ende, 16, 4, NULL },
        { "title/title_logo.png", o->title_logo, 29, 11, NULL },
    };
    const struct {
        const char *file;
        u8 *out;
        int bytes;
    } SHEETS[] = {
        { "title/menu_font.png", o->menu_font, OLD_BIG_FONT },
        { "title/winner_font.png", o->winner_font, OLD_BIG_FONT },
        { "ending/story_font.png", o->story_font, OLD_STORY_FONT },
        { "tiles/font.png", o->font, (int)sizeof o->font },
    };
    char path[PATH_MAX_LEN];
    u16 line[16] = { 0 };
    bool ok = true;
    for (size_t i = 0; ok && i < sizeof PICTURES / sizeof PICTURES[0]; i++) {
        join(path, dir, PICTURES[i].file);
        ok = load_picture(path, PICTURES[i].out, PICTURES[i].across,
                          PICTURES[i].rows, line);
        if (PICTURES[i].line != NULL) {
            memcpy(PICTURES[i].line, line, sizeof line);
        }
    }
    /* The logo's palette (the last read) is its 320th tile, as its RLE
     * entry ends with it (Title_LoadLogo reads it from there). */
    for (int i = 0; ok && i < 16; i++) {
        o->title_logo[319 * OLD_TILE + i * 2] = (u8)(line[i] >> 8);
        o->title_logo[319 * OLD_TILE + i * 2 + 1] = (u8)line[i];
    }
    for (size_t i = 0; ok && i < sizeof SHEETS / sizeof SHEETS[0]; i++) {
        join(path, dir, SHEETS[i].file);
        ok = load_tile_sheet(path, SHEETS[i].out,
                             SHEETS[i].bytes / OLD_TILE);
    }
    join(path, dir, "title");
    return ok && load_sprite_sheet(path, "sega_logo", o->title_gfx, 0x480, 48)
        && load_sprite_sheet(path, "copyright", o->title_gfx + 48 * OLD_TILE,
                             0x4B0, 80);
}

bool old_tiles_load(OldTiles *o, const char *dir)
{
    char tiles[PATH_MAX_LEN];
    memset(o, 0, sizeof *o);
    repair_icon(o->repair_icon);
    join(tiles, dir, "tiles");
    return load_maps(o, dir) && load_screens(o, dir)
        && load_sprite_sheet(tiles, "mech", &o->mech[0][0], 0,
                             (long)sizeof o->mech / OLD_TILE)
        && load_sprite_sheet(tiles, "sprites", o->sprites, 0x240,
                             OLD_SPRITES / OLD_TILE)
        && load_sprite_sheet(tiles, "hud", o->hud, 0x500, OLD_HUD / OLD_TILE)
        && load_sprite_sheet(tiles, "order_icons", &o->icons[0][0], 0,
                             (long)sizeof o->icons / OLD_TILE);
}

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
 * A map has 32 records (v_anim_tiles, assets/maps/N/anim.txt), 16 words
 * each. Word 0 is a map tile that animates (0: the record is off); words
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
