/* (Session 91) hz_extract.py's anim_pieces and write_blocks_art in C (ex.h):
 * a map's blocks as the pictures the game draws them from and Tiled shows
 * (docs/hackable.md, step 3, piece 5). */
#include "ex.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TILES       512         /* the map's */
#define BLOCKS      512
#define RECORDS     32
#define ANIM        0x4400      /* the records, in the block data */
#define STEPS_MAX   1024        /* more than any map's animation takes to come
                                   round (VULKAN's: 84) */
#define ACROSS      16
#define CYCLE_COLOURS ((1u << 2) | (1u << 11))  /* ColourCycleCRAM */

/* The animated tiles' state after a number of steps: each record's step
 * and the tile it shows, and the tile whose picture each tile holds. */
typedef struct {
    u16 step[RECORDS];
    u16 shown[RECORDS];
    u16 holds[TILES];
} Anim;

static u16 rd16(const u8 *b, u32 o)
{
    return (u16)((b[o] << 8) | b[o + 1]);
}

static u16 record_word(const u8 *blocks, int r, int i)
{
    return rd16(blocks, (u32)(ANIM + r * 32 + i * 2));
}

/* A step, as Map_AnimTilesUpdate and Map_AnimTilesUpload make it: the
 * records in order, a copy taking whatever the tile named holds by then. */
static void anim_step(Anim *a, const u8 *blocks)
{
    bool queued[RECORDS] = { false };
    for (int r = 0; r < RECORDS; r++) {
        if ((record_word(blocks, r, 0) & 0x1FF) == 0) {
            continue;                           /* off */
        }
        u16 tile = (u16)(record_word(blocks, r, a->step[r]) & 0x1FF);
        if (tile != a->shown[r]) {
            a->shown[r] = tile;
            queued[r] = true;
        }
        bool last = a->step[r] == 15
                 || (record_word(blocks, r, a->step[r] + 1) & 0x1FF) == 0;
        a->step[r] = last ? 0 : (u16)(a->step[r] + 1);
    }
    for (int r = 0; r < RECORDS; r++) {
        if (queued[r]) {
            u16 own = record_word(blocks, r, 0);
            u16 to = own & 0x1FF;
            a->holds[to] = (a->shown[r] != own) ? a->holds[a->shown[r]] : to;
        }
    }
}

/* What the tiles hold at each step until they come round: `rounds`, *n of
 * them (malloc'd). At rest and after the first step each holds itself. */
static Anim *anim_rounds(HzEx *x, const u8 *blocks, int *n)
{
    Anim *all = calloc(STEPS_MAX, sizeof *all);
    if (all == NULL) {
        ex_fail(x, "out of memory");
        return NULL;
    }
    for (int r = 0; r < RECORDS; r++) {
        all[0].shown[r] = record_word(blocks, r, 0) & 0x1FF;
    }
    for (int t = 0; t < TILES; t++) {
        all[0].holds[t] = (u16)t;
    }
    for (int k = 1; k < STEPS_MAX; k++) {
        all[k] = all[k - 1];
        anim_step(&all[k], blocks);
        for (int first = 0; first < k; first++) {
            if (memcmp(&all[first], &all[k], sizeof all[k]) != 0) {
                continue;
            }
            if (first > 1 || memcmp(all[0].holds, all[first].holds,
                                    sizeof all[0].holds) != 0) {
                ex_fail(x, "the animated tiles start another way than they "
                           "go round");
                free(all);
                return NULL;
            }
            memmove(all, all + first, (size_t)(k - first) * sizeof *all);
            *n = k - first;
            return all;
        }
    }
    ex_fail(x, "the animated tiles never come round");
    free(all);
    return NULL;
}

/* How many of the rounds' n steps tile t goes through before it repeats;
 * 0: it never changes. */
static int piece_steps(const Anim *rounds, int n, int t)
{
    bool moves = false;
    for (int k = 0; k < n; k++) {
        moves = moves || rounds[k].holds[t] != t;
    }
    for (int len = 1; moves && len <= n; len++) {
        bool same = n % len == 0;
        for (int k = len; same && k < n; k++) {
            same = rounds[k].holds[t] == rounds[k - len].holds[t];
        }
        if (same) {
            return len;
        }
    }
    return 0;
}

static bool draws(const u8 *tiles, int t)
{
    for (int i = 0; i < 32; i++) {
        if (tiles[t * 32 + i] != 0) {
            return true;
        }
    }
    return false;
}

/* A block of the map's own: its spare numbers are $FExx and $FFFF all
 * through. */
static bool block_used(const u8 *blocks, int b)
{
    for (int i = 0; i < 16; i++) {
        if (rd16(blocks, (u32)(b * 32 + i * 2)) < 0xFE00) {
            return true;
        }
    }
    return false;
}

/* write_blocks_art's "size" and "palette". */
static ExJson *size_json(int w, int h)
{
    return exj_push(exj_push(exj_array(), exj_int(w)), exj_int(h));
}

static bool any_colour(const ExCanvas *c, u32 colours)
{
    for (int i = 0; i < c->w * c->h; i++) {
        if ((colours >> c->px[i]) & 1) {
            return true;
        }
    }
    return false;
}

/* The mask FOLDER/NAME of the canvas's `colours`, named KEY in `desc`;
 * nothing where it has none of them. */
static bool mask(HzEx *x, const char *folder, const char *name,
                 const ExCanvas *c, u32 colours, ExJson *desc,
                 const char *key)
{
    if (!any_colour(c, colours)) {
        return true;
    }
    char rel[EX_PATH];
    snprintf(rel, sizeof rel, "%s/%s", folder, name);
    exj_set(desc, key, exj_str(name));
    return exc_save_mask(x, rel, c, (u16)colours);
}

bool ex_write_blocks_art(HzEx *x, const char *folder, const u8 *tiles,
                         u32 tiles_len, const u8 *blocks, const u16 *pal)
{
    int n = 0;
    Anim *rounds = anim_rounds(x, blocks, &n);
    ExCanvas sheet = { 0, 0, NULL }, over = { 0, 0, NULL };
    ExCanvas anim = { 0, 0, NULL };
    bool ok = rounds != NULL && exc_new(x, &sheet, 512, 1024)
           && exc_new(x, &over, 512, 1024);

    /* The moving tiles some block draws, in turn, and what they show. */
    int piece[TILES], steps[TILES], picture[TILES];
    int pieces = 0, pictures = 0;
    bool drawn[TILES] = { false }, shown[TILES] = { false };
    for (int b = 0; ok && b < BLOCKS; b++) {
        for (int i = 0; block_used(blocks, b) && i < 16; i++) {
            drawn[rd16(blocks, (u32)(b * 32 + i * 2)) & 0x1FF] = true;
        }
    }
    for (int t = 0; ok && t < TILES; t++) {
        steps[t] = drawn[t] ? piece_steps(rounds, n, t) : 0;
        piece[t] = (steps[t] != 0) ? pieces++ : -1;
        for (int k = 0; k < steps[t]; k++) {
            shown[rounds[k].holds[t]] = true;
        }
    }
    for (int t = 0; ok && t < TILES; t++) {
        picture[t] = shown[t] ? pictures++ : -1;
    }

    ExJson *places = exj_object();
    for (int b = 0; ok && b < BLOCKS; b++) {
        if (!block_used(blocks, b)) {
            continue;
        }
        ExJson *rows = exj_array();
        bool moves = false;
        char row[64];
        size_t at = 0;
        for (int i = 0; ok && i < 16; i++) {
            u16 w = rd16(blocks, (u32)(b * 32 + i * 2));
            int t = w & 0x1FF;
            bool h = (w & 0x800) != 0, v = (w & 0x1000) != 0;
            int px = (b % ACROSS) * 32 + (i % 4) * 8;
            int py = (b / ACROSS) * 32 + (i / 4) * 8;
            ok = exc_tile(x, &sheet, tiles, tiles_len, (u32)t, px, py, h, v);
            for (int k = 0; t < 0x40 && draws(tiles, t) && k < 64; k++) {
                over.px[(py + k / 8) * over.w + px + k % 8] = 15;
            }
            at = (i % 4 == 0) ? 0 : at;
            const char *gap = (i % 4 == 0) ? "" : " ";
            if (piece[t] >= 0) {
                moves = true;
                at += (size_t)snprintf(row + at, sizeof row - at,
                                       "%s%d%s%s", gap, piece[t],
                                       h ? "h" : "", v ? "v" : "");
            } else {
                at += (size_t)snprintf(row + at, sizeof row - at, "%s-", gap);
            }
            if (i % 4 == 3) {
                exj_push(rows, exj_str(row));
            }
        }
        if (moves) {
            char key[8];
            snprintf(key, sizeof key, "%d", b);
            exj_set(places, key, rows);
        } else {
            exj_free(rows);
        }
    }

    ExJson *desc = exj_set(exj_object(), "size", size_json(512, 1024));
    ExJson *made = exj_array();
    for (int i = 0; i < 16; i++) {
        exj_push(made, exj_strf("$%04X", (unsigned)pal[i]));
    }
    exj_set(desc, "palette", made);
    char rel[EX_PATH];
    snprintf(rel, sizeof rel, "%s/blocks.png", folder);
    ok = ok && exc_save_rgba(x, rel, &sheet, pal)
            && mask(x, folder, "blocks_over.png", &over, 1u << 15, desc,
                    "over")
            && mask(x, folder, "blocks_slots.png", &sheet, CYCLE_COLOURS,
                    desc, "slots");

    if (ok && pieces > 0) {
        ok = exc_new(x, &anim, ACROSS * 8,
                     (pictures + ACROSS - 1) / ACROSS * 8);
        for (int t = 0; ok && t < TILES; t++) {
            int k = picture[t];
            ok = k < 0 || exc_tile(x, &anim, tiles, tiles_len, (u32)t,
                                   (k % ACROSS) * 8, (k / ACROSS) * 8, false,
                                   false);
        }
        ExJson *a = exj_set(exj_object(), "file", exj_str("anim.png"));
        exj_set(a, "size", size_json(anim.w, anim.h));
        snprintf(rel, sizeof rel, "%s/anim.png", folder);
        ok = ok && exc_save_rgba(x, rel, &anim, pal)
                && mask(x, folder, "anim_slots.png", &anim, CYCLE_COLOURS, a,
                        "slots");
        ExJson *list = exj_array();
        for (int t = 0; ok && t < TILES; t++) {
            if (piece[t] < 0) {
                continue;
            }
            ExJson *one = exj_array();
            for (int k = 0; k < steps[t]; k++) {
                exj_push(one, exj_int(picture[rounds[k].holds[t]]));
            }
            exj_push(list, one);
        }
        exj_set(a, "pieces", list);
        exj_set(a, "blocks", places);
        exj_set(desc, "anim", a);
        places = NULL;
    }
    exj_free(places);
    exj_set(desc, "source",
            exj_str("pack_map_tiles by blocks.txt's words, moved as the "
                    "records of pack_map_blocks say (v_anim_tiles), in "
                    "MapPalettes"));
    exc_free(&sheet);
    exc_free(&over);
    exc_free(&anim);
    free(rounds);
    if (!ok) {
        exj_free(desc);
        return false;
    }
    snprintf(rel, sizeof rel, "%s/blocks.json", folder);
    return ex_write_json(x, rel, desc);
}
