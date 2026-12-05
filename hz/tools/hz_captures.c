/* hz_captures: the CAPTURES patch (docs/captures.md; terrain.c's
 * unit_capture) on every outpost of every map, with no window and no
 * sound. An INFANTRY of either side and each order (all 16 numbers) is
 * stood on the outpost's middle block, where its next move (Units_
 * UpdateTeam, the game's own) finds the outpost's event, with the outpost
 * held five ways: nobody's; nobody's with 3 of its side's; the other
 * side's (4 of theirs); its own side's with 1 of the other's (3 of its
 * own); its own side's whole (4). Every case is played with six sets of
 * PATCHES: none, the page's default, the default and CAPTURES, every
 * patch, every patch but CAPTURES, CAPTURES alone.
 *
 *     hz_captures ASSETS [--map N]
 *
 * What must happen: the original's rule (TerrainEv_Outpost), with no
 * regard to the order: an INFANTRY is used up when its side's hold is
 * under 4, the hold + 1, the other side's - 1 (not under 0), its side's
 * unit and INFANTRY counts - 1, and at 4 the outpost its side's (the
 * outposts' counts moved over). With CAPTURES only one ordered to an
 * outpost (AT-101, 3; AT-101H, 9) is; any other walks on as it was, and
 * the outpost stays as it was. A line a map on stdout, "ok" and the
 * cases, or each case that failed (the first 20); exit 1 if any failed. */

#include "../src/core/video.h"
#include "../src/game/game.h"
#include "../src/game/tick.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    HOLD_NOBODY,
    HOLD_NOBODY_3,
    HOLD_THEIRS,
    HOLD_OWN_3,
    HOLD_OWN_4,
    HOLDS
};

static const char *const HOLD_NAME[HOLDS] = {
    "nobody's", "nobody's, 3 of its side's", "the other side's",
    "its side's, 3 and 1", "its side's, 4"
};

static const u32 SETS[] = {
    0,
    HZ_FIX_DEFAULT,
    HZ_FIX_DEFAULT | HZ_FIX_CAPTURES,
    HZ_FIX_ALL,
    HZ_FIX_ALL & ~HZ_FIX_CAPTURES,
    HZ_FIX_CAPTURES
};
#define SET_COUNT ((int)(sizeof SETS / sizeof SETS[0]))

#define SHOW_FAILS 20

/* What a case changes, put back before the next. */
typedef struct {
    HzPost  posts[HZ_POST_CLEARED];
    u8      outpost_count[4];
    u32     unit_count[2];
    u32     unit_type_count[2][16];
    HzMapFx mapfx[HZ_MAPFX];
    u8      sfx_priority;
    u8      sfx_queued;
} Saved;

static void save(const HzGame *g, Saved *s)
{
    memcpy(s->posts, g->posts, sizeof s->posts);
    memcpy(s->outpost_count, g->outpost_count, sizeof s->outpost_count);
    memcpy(s->unit_count, g->unit_count, sizeof s->unit_count);
    memcpy(s->unit_type_count, g->unit_type_count, sizeof s->unit_type_count);
    memcpy(s->mapfx, g->mapfx, sizeof s->mapfx);
    s->sfx_priority = g->sfx_priority;
    s->sfx_queued = g->sfx_queued;
}

static void restore(HzGame *g, const Saved *s)
{
    memcpy(g->posts, s->posts, sizeof s->posts);
    memcpy(g->outpost_count, s->outpost_count, sizeof s->outpost_count);
    memcpy(g->unit_count, s->unit_count, sizeof s->unit_count);
    memcpy(g->unit_type_count, s->unit_type_count, sizeof s->unit_type_count);
    memcpy(g->mapfx, s->mapfx, sizeof s->mapfx);
    g->sfx_priority = s->sfx_priority;
    g->sfx_queued = s->sfx_queued;
}

static bool music_on(void *user)
{
    (void)user;
    return false;
}

/* Two players (no CPU, no start units) on `map` with `fixes`, to the
 * game's first frame. */
static bool start(HzGame *g, Video *video, const HzAssets *as, int map,
                  u32 fixes)
{
    video_init(video);
    game_init(g, as, video);
    g->snd_music_on = music_on;
    g->fixes = fixes;
    g->hw_version = 0xA0;
    snd_init(g);
    g->options[0] = 0;
    g->options[1] = 0;
    g->options[2] = 0xFF;
    g->options[3] = (u8)map;
    if (!tick_new(g, NULL, NULL)) {
        return false;
    }
    g->rng_seed_saved = 1;
    tick_start(g, NULL, NULL);
    return true;
}

/* An INFANTRY of `team` with `order` at (x, y), standing, on an event
 * (so Units_UpdateTeam moves it and looks at the ground under it). */
static void place(HzGame *g, HzUnit *u, int team, u8 order, s16 x, s16 y)
{
    const HzUnitStats *st = unit_stats_for(g, UNIT_INFANTRY);
    unit_clear(u);
    u->flags = (u8)(UNIT_ACTIVE | (team ? UNIT_TEAM2 : 0));
    u->type = UNIT_INFANTRY;
    u->order = order;
    u->size = st->size;
    u->hp = st->hp;
    u->fuel = st->fuel;
    u->fuel_use = st->fuel_use;
    u->ammo = st->ammo;
    u->missiles = st->missiles;
    u->max_speed = st->speed;
    u->sprite_size = (u16)(st->sprite_size << 8);
    u->turret = st->overlay;
    u->power = st->power;
    u->x = x;
    u->y = y;
    u->blocked = PROBE_EVENT;
}

/* Where an INFANTRY finds outpost i's event and nothing in its way:
 * from 8 px up and left of the outpost's centre, in rings out to 24. */
static bool find_spot(HzGame *g, HzUnit *u, int i, s16 *ox, s16 *oy)
{
    const HzPost *p = &g->posts[i];
    for (int r = 0; r <= 24; r += 2) {
        for (int dy = -r; dy <= r; dy += 2) {
            for (int dx = -r; dx <= r; dx += 2) {
                if (abs(dx) != r && abs(dy) != r) {
                    continue;
                }
                s16 x = (s16)(p->x - 8 + dx);
                s16 y = (s16)(p->y - 8 + dy);
                place(g, u, 0, ORDER_STAND, x, y);
                obj_check_terrain(g, u);
                u16 hit = g->hit_flags;
                bool found = (hit & PROBE_EVENT)
                             && !(hit & (PROBE_TILE | PROBE_OBJECT))
                             && (g->terrain_event & 0x0F) == 0x2
                             && ((g->terrain_event3 >> 10) & 0x0F) == i;
                if (found) {
                    *ox = x;
                    *oy = y;
                    unit_clear(u);
                    return true;
                }
            }
        }
    }
    unit_clear(u);
    return false;
}

typedef struct {
    int map;
    u32 fixes;
    int cases;
    int fails;
} Tally;

/* One case: returns true when what happened is what must. */
static bool run_case(HzGame *g, const Saved *s, Tally *t, int i, s16 x,
                     s16 y, int team, u8 order, int hold)
{
    restore(g, s);
    HzPost *p = &g->posts[i];
    int other = team ^ 1;
    u8 own_flags = (u8)(POST_USED | POST_OWNED | (team ? POST_TEAM2 : 0));
    u8 their_flags = (u8)(POST_USED | POST_OWNED | (other ? POST_TEAM2 : 0));
    switch (hold) {
    case HOLD_NOBODY:
        p->flags = POST_USED;
        p->hold[team] = 0;
        p->hold[other] = 0;
        break;
    case HOLD_NOBODY_3:
        p->flags = POST_USED;
        p->hold[team] = 3;
        p->hold[other] = 0;
        break;
    case HOLD_THEIRS:
        p->flags = their_flags;
        p->hold[team] = 0;
        p->hold[other] = 4;
        break;
    case HOLD_OWN_3:
        p->flags = own_flags;
        p->hold[team] = 3;
        p->hold[other] = 1;
        break;
    default:
        p->flags = own_flags;
        p->hold[team] = 4;
        p->hold[other] = 0;
        break;
    }
    g->unit_count[team] = 10;
    g->unit_type_count[team][UNIT_INFANTRY] = 5;
    HzPost before = *p;
    u8 counts[4];
    memcpy(counts, g->outpost_count, sizeof counts);

    HzUnit *u = unit_at(g, team, 0);
    place(g, u, team, order, x, y);
    grid_mark_unit(g, u);
    units_update_team(g, team);

    bool to_post = order == ORDER_OUTPOST || order == ORDER_CAPTURE;
    bool want = before.hold[team] < 4
                && (!(t->fixes & HZ_FIX_CAPTURES) || to_post);
    bool ok;
    if (want) {
        u8 hold_own = (u8)(before.hold[team] + 1);
        u8 hold_other = (u8)(before.hold[other] ? before.hold[other] - 1 : 0);
        bool taken = hold_own == 4 && before.flags != own_flags;
        u8 want_counts[4];
        memcpy(want_counts, counts, sizeof want_counts);
        if (taken) {
            want_counts[team]++;
            if (before.flags & POST_OWNED) {
                want_counts[other]--;
            } else {
                want_counts[2]--;
            }
        }
        ok = u->flags == 0
             && p->hold[team] == hold_own && p->hold[other] == hold_other
             && p->flags == (taken ? own_flags : before.flags)
             && g->unit_count[team] == 9
             && g->unit_type_count[team][UNIT_INFANTRY] == 4
             && memcmp(g->outpost_count, want_counts, sizeof want_counts) == 0;
    } else {
        ok = u->flags == (u8)(UNIT_ACTIVE | (team ? UNIT_TEAM2 : 0))
             && u->x == x && u->y == y
             && p->flags == before.flags
             && p->hold[team] == before.hold[team]
             && p->hold[other] == before.hold[other]
             && g->unit_count[team] == 10
             && g->unit_type_count[team][UNIT_INFANTRY] == 5
             && memcmp(g->outpost_count, counts, sizeof counts) == 0;
    }
    t->cases++;
    if (!ok) {
        if (t->fails < SHOW_FAILS) {
            printf("map %d fixes %X: outpost %d, P%d's INFANTRY, order %d, "
                   "the outpost %s: should %s; the INFANTRY %s, holds %d/%d "
                   "(were %d/%d), flags %02X (were %02X)\n",
                   t->map, (unsigned)t->fixes, i, team + 1, order,
                   HOLD_NAME[hold], want ? "be used up" : "walk on",
                   u->flags ? "is there" : "is gone",
                   p->hold[team], p->hold[other], before.hold[team],
                   before.hold[other], p->flags, before.flags);
        }
        t->fails++;
    }
    if (u->flags != 0) {
        grid_clear_unit(g, u);
        u->flags = 0;
    }
    return ok;
}

/* Every case on `map` with `fixes`; false if the map has an outpost with
 * no spot or doesn't load. */
static bool run_map(HzGame *g, Video *video, const HzAssets *as, Tally *t)
{
    if (!start(g, video, as, t->map, t->fixes)) {
        printf("map %d fixes %X: doesn't load\n", t->map, (unsigned)t->fixes);
        return false;
    }
    Saved saved;
    save(g, &saved);
    HzUnit *u = unit_at(g, 0, 0);
    for (int i = 0; i < HZ_POST_OUTPOSTS; i++) {
        if (g->posts[i].flags == 0) {
            continue;
        }
        s16 x;
        s16 y;
        if (!find_spot(g, u, i, &x, &y)) {
            printf("map %d: outpost %d, no spot that finds its event\n",
                   t->map, i);
            return false;
        }
        for (int team = 0; team < 2; team++) {
            for (int order = 0; order < 16; order++) {
                for (int hold = 0; hold < HOLDS; hold++) {
                    run_case(g, &saved, t, i, x, y, team, (u8)order, hold);
                }
            }
        }
    }
    restore(g, &saved);
    return true;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: hz_captures ASSETS [--map N]\n");
        return 2;
    }
    int first = 0;
    int last = HZ_MAPS - 1;
    for (int i = 2; i + 1 < argc; i += 2) {
        if (strcmp(argv[i], "--map") == 0) {
            first = atoi(argv[i + 1]);
            last = first;
        } else {
            return 2;
        }
    }
    if (first < 0 || last >= HZ_MAPS) {
        return 2;
    }
    static HzAssets assets;
    if (!hz_assets_load(&assets, argv[1])) {
        return 1;
    }
    static HzGame game;
    static Video video;
    bool all_ok = true;
    for (int map = first; map <= last; map++) {
        int cases = 0;
        int fails = 0;
        bool loaded = true;
        for (int s = 0; s < SET_COUNT; s++) {
            Tally t = { map, SETS[s], 0, 0 };
            if (!run_map(&game, &video, &assets, &t)) {
                loaded = false;
            }
            cases += t.cases;
            fails += t.fails;
        }
        if (fails == 0 && loaded) {
            printf("map %d: ok, %d cases\n", map, cases);
        } else {
            printf("map %d: %d of %d cases failed\n", map, fails, cases);
            all_ok = false;
        }
    }
    return all_ok ? 0 : 1;
}
