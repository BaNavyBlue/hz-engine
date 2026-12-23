/* (Session 78) hz_extract.py's extract_tiles in C (ex.h): the sprite
 * sheets (mech, sprites, hud, order icons) with their JSON, the font, the
 * game's palettes and colour cycles, and the HUD strip's nametable. The
 * groups are hz_extract.py's: the port's names for the tiles. */
#include "ex.h"

#include <stdio.h>
#include <string.h>

#define COUNT(a) ((int)(sizeof (a) / sizeof (a)[0]))

static const ExGroup MECH_GROUPS[] = {
    { "mech frames: $00-$2F robot, $30-$39 jet, $3A-$3F transforming",
      0x000, 4, 4, 64, false },
};

static const ExGroup SPRITE_GROUPS[] = {   /* VRAM tiles $240-$4FF */
    { "AMR-51D: headings 0-4", 0x240, 3, 3, 5, false },
    { "TAX-52: headings 0-4", 0x26D, 3, 3, 5, false },
    { "SAM-42: headings 0-4", 0x29A, 3, 3, 5, false },
    { "ST-57U: headings 0-4", 0x2C7, 3, 3, 5, false },
    { "SUPPLY: headings 0-4", 0x2F4, 3, 3, 5, false },
    { "GRM-34A: headings 0-4", 0x321, 3, 3, 5, false },
    { "TAX-52 turret: headings 0-4", 0x34E, 3, 3, 5, false },
    { "ST-57U turret: headings 0-4", 0x37B, 3, 3, 5, false },
    { "order menu pictures (UnitMenuTiles): INFANTRY, TAX-52, ST-57U, FWA",
      0x3A8, 3, 3, 4, false },
    { "tiles $3CC-$3EB, blank: nothing draws them", 0x3CC, 1, 1, 32, false },
    { "FWA: headings 0-4", 0x3EC, 2, 2, 5, false },
    { "INFANTRY: headings 0-15", 0x400, 2, 2, 16, false },
    { "INFANTRY: headings 0-15, other step", 0x440, 2, 2, 16, false },
    { "INFANTRY dying: 15 - HP", 0x480, 2, 2, 16, false },
    { "radar, blank (RadarBlank)", 0x4C0, 8, 8, 1, true },
};

static const ExGroup HUD_GROUPS[] = {      /* VRAM tiles $500-$5FF */
    { "divider between the views", 0x500, 4, 4, 1, false },
    { "explosion (ExplosionFrames)", 0x510, 3, 3, 6, false },
    { "jet shadow", 0x570, 4, 4, 1, false },
    { "unit out of fuel or ammo", 0x590, 2, 2, 1, false },
    { "outpost hold bar, P1", 0x594, 1, 4, 1, false },
    { "outpost hold bar, P2", 0x598, 1, 4, 1, false },
    { "HQ hit warning", 0x5A3, 3, 3, 1, false },
    { "HUD bar cells: HUD_QueueBar, see the README", 0x5B0, 1, 1, 15,
      false },
    { "unit building", 0x5C0, 3, 3, 1, false },
    { "unit ready", 0x5C9, 3, 3, 1, false },
    { "missile warning arrow", 0x5D2, 2, 2, 1, false },
};

static const ExGroup ORDER_ICON_GROUPS[] = {   /* HUDIcons */
    { "order icons (HUDIcons): orders 0-15, by OrderInfo", 0x00, 2, 2, 16,
      false },
};

/* (Session 89) hz_extract.py's UNIT_ART: a thing's five headings, w x h
 * tiles each from `first`. */
static const struct {
    const char *thing;
    int w, h, first;
    const char *name;
} UNIT_ART[] = {
    { "amr_51d", 3, 3, 0x240, "AMR-51D" },
    { "tax_52", 3, 3, 0x26D, "TAX-52" },
    { "sam_42", 3, 3, 0x29A, "SAM-42" },
    { "st_57u", 3, 3, 0x2C7, "ST-57U" },
    { "supply", 3, 3, 0x2F4, "SUPPLY" },
    { "grm_34a", 3, 3, 0x321, "GRM-34A" },
    { "tax_52_turret", 3, 3, 0x34E, "TAX-52's turret" },
    { "st_57u_turret", 3, 3, 0x37B, "ST-57U's turret" },
    { "fwa", 2, 2, 0x3EC, "FWA" },
};

/* (Session 90) hz_extract.py's TRUCK_COLOURS and MECHANIC_COLOURS: the
 * REPAIR patch's truck and mechanic (docs/repair.md; the port's own), the
 * SUPPLY's and the INFANTRY's tiles with colour c as the table's c. */
static const u8 TRUCK_COLOURS[16] = {
    0, 1, 2, 3, 3, 15, 6, 7, 8, 9, 10, 11, 12, 12, 6, 14
};
static const u8 MECHANIC_COLOURS[16] = {
    0, 1, 2, 3, 4, 5, 6, 2, 12, 9, 10, 11, 12, 13, 14, 15
};

/* The headings' names, heading_0 on, of a vehicle's five. */
static const char *const HEADINGS[5] = {
    "heading_0", "heading_1", "heading_2", "heading_3", "heading_4"
};

/* A picture of one w x h sprite of the HUD's tiles from VRAM tile
 * `tile`, art/sprites/THING/, in palette line `pal`. */
static bool hud_picture(HzEx *x, const u8 *hud, const char *thing, int w,
                        int h, int tile, const u16 *pal, const char *source)
{
    int cells[16];
    for (int n = 0; n < w * h; n++) {
        cells[n] = tile - 0x500 + (n % w) * h + n / w;
    }
    return ex_write_art(x, "sprites", thing, hud, 0x2000, cells, 0, w, h, pal,
                        0, source);
}

/* (Session 90) The HUD tiles' sprites, a picture a frame. `cycling`: line
 * 0's colours 2 and $B at the colour cycles' first step. */
static bool ex_hud_art(HzEx *x, const u8 *hud, const u16 *line1,
                       const u16 *cycling)
{
    /* The shots (Shot_FireBullet, Shot_FireMissile, Shots_UpdateTeam);
     * each frame by its tile - $500. */
    static const char *const BULLET[4] = { "p1", "p2", "p1_air", "p2_air" };
    static const int BULLET_AT[4] = { 0x4C, 0x4D, 0x4E, 0x4F };
    char names[32][24];
    const char *missile[32];
    int missile_at[32];
    for (int i = 0; i < 32; i++) {
        snprintf(names[i], sizeof names[i], "p%d_heading_%d", i / 16 + 1,
                 i % 16);
        missile[i] = names[i];
        missile_at[i] = 0x50 + i;
    }
    static const char *const BURST[4] = { "0", "1", "2", "3" };
    static const int BURST_AT[4] = { 0x80, 0x84, 0x88, 0x8C };
    /* The alerts and marks over a view, the order menu's radar. */
    static const char *const SIDES[2] = { "p1", "p2" };
    static const int BAR_AT[2] = { 0x94, 0x98 };
    static const char *const ALERT[3] = { "hq_hit", "building", "ready" };
    static const int ALERT_AT[3] = { 0xA3, 0xC0, 0xC9 };
    static const int MECH_AT[2] = { 0x9C, 0x9D };
    static const char *const POST[5] = {
        "p1_hq", "p2_hq", "p1", "p2", "neutral"
    };
    static const int POST_AT[5] = { 0x9E, 0x9F, 0xA0, 0xA1, 0xA2 };

    const struct {
        const char *thing;
        int w, h;
        const char *const *keys;
        const int *firsts;
        int n;
        const u16 *pal;
        u16 slots;
        const char *source;
    } THINGS[] = {
        { "bullet", 1, 1, BULLET, BULLET_AT, 4, line1, 0,
          "HUDTiles $54C-$54F in GamePalettes line 1: a bullet "
          "(Shot_FireBullet), p1 and p2 fired on the ground by that side, "
          "p1_air and p2_air from the air" },
        { "missile", 1, 1, missile, missile_at, 32, line1, 0,
          "HUDTiles $550-$56F in GamePalettes line 1: a missile "
          "(Shot_FireMissile, Shots_UpdateTeam) at each of the 16 headings, "
          "P1's ($550 + heading) and P2's ($560 + heading)" },
        { "shot_burst", 2, 2, BURST, BURST_AT, 4, line1, 0,
          "HUDTiles $580-$58F in GamePalettes line 1: where a bullet or a "
          "missile ends (Shots_UpdateTeam), a frame a step" },
        { "outpost_bar", 1, 4, SIDES, BAR_AT, 2, line1, 0,
          "HUDTiles $594-$59B in GamePalettes line 1: a side's hold on an "
          "outpost (Sprites_DrawOutpostBars), 1 to 4: so many of its "
          "cells from the top" },
        { "alert", 3, 3, ALERT, ALERT_AT, 3, line1, 0,
          "HUDTiles $5A3-$5AB, $5C0-$5D1 in GamePalettes line 1: "
          "Sprites_DrawAlerts, the HQ under fire, a unit being built, a "
          "unit ready" },
        { "radar_mech", 1, 1, SIDES, MECH_AT, 2, cycling,
          (1u << 2) | (1u << 11),
          "HUDTiles $59C-$59D: a mech on the order menu's radar "
          "(Sprites_DrawOrderMenu), in palette line 0's colours 2 and $B, "
          "which ColourCycles writes in a game (its first step here)" },
        { "radar_post", 1, 1, POST, POST_AT, 5, line1, 0,
          "HUDTiles $59E-$5A2 in GamePalettes line 1: an HQ or an outpost "
          "on the order menu's map radar (Radar_PlotMap), by its side" },
    };
    bool ok = true;
    for (int i = 0; i < COUNT(THINGS) && ok; i++) {
        const ExFrames f = {
            .kind = "sprites", .thing = THINGS[i].thing, .tiles = hud,
            .len = 0x2000, .w = THINGS[i].w, .h = THINGS[i].h,
            .keys = THINGS[i].keys, .firsts = THINGS[i].firsts,
            .n = THINGS[i].n, .pal = THINGS[i].pal,
            .slots = THINGS[i].slots, .source = THINGS[i].source
        };
        ok = ex_write_frames(x, &f);
    }
    return ok
        && hud_picture(x, hud, "out_of_supplies", 2, 2, 0x590, line1,
                       "HUDTiles $590-$593 in GamePalettes line 1: blinks "
                       "over a unit out of fuel, or of ammo and missiles "
                       "(Sprites_DrawUnits)")
        && hud_picture(x, hud, "missile_arrow", 2, 2, 0x5D2, line1,
                       "HUDTiles $5D2-$5D5 in GamePalettes line 1: a "
                       "missile homing in from that side of the view "
                       "(Sprites_DrawAlerts)")
        && hud_picture(x, hud, "divider", 4, 4, 0x500, line1,
                       "HUDTiles $500-$50F in GamePalettes line 1: the bar "
                       "between the two views of a split screen, one under "
                       "another from the HUD strip down (VDP_Init, the "
                       "first six sprites)");
}

/* (Session 89) extract_sprite_art: the units', the mech's and the
 * blasts' frames as pictures (art/units/, art/sprites/), made in P1's
 * palette line (2), each with its team mask: the colours P2's line (3)
 * gives instead (team_colours). (Session 90) And every other sprite: the
 * repair truck and its mechanics, and ex_hud_art's. */
static bool ex_sprite_art(HzEx *x, const u8 *mech, const u8 *sprite,
                          const u8 *hud, const u16 *line1, const u16 *line2,
                          const u16 *line3, const u16 *cycles)
{
    u16 team = 0;
    for (int c = 1; c < 16; c++) {
        if (line2[c] != line3[c]) {
            team |= (u16)(1u << c);
        }
    }
    char source[512];
    bool ok = true;
    for (int u = 0; u < COUNT(UNIT_ART) && ok; u++) {
        int size = UNIT_ART[u].w * UNIT_ART[u].h;
        int firsts[5];
        for (int d = 0; d < 5; d++) {
            firsts[d] = UNIT_ART[u].first - 0x240 + d * size;
        }
        snprintf(source, sizeof source,
                 "SpriteTiles $%X-$%X (%s: headings 0-4) in GamePalettes "
                 "line 2, P1's; P2's in line 3, by the team masks. "
                 "UnitDirTable (data/units.json's \"sprites\") gives each "
                 "of the 16 headings one of them, mirrored or not",
                 (unsigned)UNIT_ART[u].first,
                 (unsigned)(UNIT_ART[u].first + 5 * size - 1),
                 UNIT_ART[u].name);
        const ExFrames f = {
            .kind = "units", .thing = UNIT_ART[u].thing, .tiles = sprite,
            .len = 0x5800, .w = UNIT_ART[u].w, .h = UNIT_ART[u].h,
            .keys = HEADINGS, .firsts = firsts, .n = 5, .pal = line2,
            .team = team, .source = source
        };
        ok = ex_write_frames(x, &f);
    }

    char names[64][24];
    const char *keys[64];
    int firsts[64];
    for (int i = 0; i < 64; i++) {
        keys[i] = names[i];
    }
    static const char *const INFANTRY[3] = {
        "heading_%d", "heading_%d_step", "dying_%d"
    };
    for (int k = 0; k < 3; k++) {
        for (int d = 0; d < 16; d++) {
            snprintf(names[k * 16 + d], sizeof names[0], INFANTRY[k], d);
            firsts[k * 16 + d] = 0x400 + k * 0x40 - 0x240 + d * 4;
        }
    }
    ExFrames men = {
        .kind = "units", .thing = "infantry", .tiles = sprite, .len = 0x5800,
        .w = 2, .h = 2, .keys = keys, .firsts = firsts, .n = 48,
        .pal = line2, .team = team,
        .source = "SpriteTiles $400-$4BF in GamePalettes line 2, "
                  "P1's; P2's in line 3, by the team masks. "
                  "heading_N: INFANTRY aiming at heading N ($400 + "
                  "4N); heading_N_step: the other step of its walk "
                  "($440 + 4N), every other tick while it moves; "
                  "dying_N: N = 15 - its HP, as it dies ($480 + 4N)"
    };
    ok = ok && ex_write_frames(x, &men);
    men.thing = "mechanic";
    men.colours = MECHANIC_COLOURS;
    men.source = "The REPAIR patch's mechanic (docs/repair.md): the "
                 "INFANTRY's frames (SpriteTiles $400-$4BF), each colour as "
                 "data/repair.json's \"mechanic_colours\" turn it, in "
                 "GamePalettes line 2, P1's; P2's in line 3, by the team "
                 "masks";
    ok = ok && ex_write_frames(x, &men);
    int truck_at[5];
    for (int d = 0; d < 5; d++) {
        truck_at[d] = 0x2F4 - 0x240 + d * 9;
    }
    const ExFrames truck = {
        .kind = "units", .thing = "repair", .tiles = sprite, .len = 0x5800,
        .w = 3, .h = 3, .keys = HEADINGS, .firsts = truck_at, .n = 5,
        .pal = line2, .team = team, .colours = TRUCK_COLOURS,
        .source = "The REPAIR patch's truck (docs/repair.md): the SUPPLY's "
                  "headings 0-4 (SpriteTiles $2F4-$320), each colour as "
                  "data/repair.json's \"truck_colours\" turn it, in "
                  "GamePalettes line 2, P1's; P2's in line 3, by the team "
                  "masks"
    };
    ok = ok && ex_write_frames(x, &truck);

    for (int f = 0; f < 64; f++) {
        snprintf(names[f], sizeof names[f], "%02X", (unsigned)f);
        firsts[f] = f * 16;
    }
    const ExFrames mechs = {
        .kind = "sprites", .thing = "mech", .tiles = mech, .len = 0x8000,
        .w = 4, .h = 4, .keys = keys, .firsts = firsts, .n = 64,
        .pal = line2, .team = team,
        .source = "MechFrames in GamePalettes line 2, P1's (tiles "
                  "$200); P2's in line 3 (tiles $210), by the team "
                  "masks. Frames $00-$2F the robot, $30-$39 the jet, "
                  "$3A-$3F transforming (the mech's frame, "
                  "mech_frame); a destroyed mech's debris is its "
                  "frame in 16 pieces, a tile each"
    };
    ok = ok && ex_write_frames(x, &mechs);
    for (int n = 0; n < 6; n++) {
        snprintf(names[n], sizeof names[n], "%d", n);
        firsts[n] = 0x10 + n * 9;
    }
    const ExFrames blast = {
        .kind = "sprites", .thing = "explosion", .tiles = hud, .len = 0x2000,
        .w = 3, .h = 3, .keys = keys, .firsts = firsts, .n = 6, .pal = line1,
        .source = "HUDTiles $510-$545 in GamePalettes line 1: a unit "
                  "destroyed (ExplosionFrames, data/units.json's "
                  "\"explosion_frames\": by 15 - its HP)"
    };
    u16 cycling[16] = { 0 };
    cycling[2] = cycles[0];
    cycling[11] = cycles[16];
    return ok
        && ex_write_frames(x, &blast)
        && hud_picture(x, hud, "jet_shadow", 4, 4, 0x570, line1,
                       "HUDTiles $570-$57F in GamePalettes line 1: a jet's "
                       "shadow (Sprites_DrawMechJet), its altitude to the "
                       "right of the jet")
        && ex_hud_art(x, hud, line1, cycling);
}

/* (Session 90) extract_menu_art: the order menu's pictures (art/menu/):
 * the units that have one of their own there, and the orders' icons. */
static bool ex_menu_art(HzEx *x, const u8 *sprite, const u8 *icons,
                        const u16 *line1, const u16 *line2, const u16 *line3)
{
    u16 team = 0;
    for (int c = 1; c < 16; c++) {
        if (line2[c] != line3[c]) {
            team |= (u16)(1u << c);
        }
    }
    static const char *const UNIT[4] = { "infantry", "tax_52", "st_57u",
                                         "fwa" };
    static const int UNIT_AT[4] = { 0x3A8 - 0x240, 0x3B1 - 0x240,
                                    0x3BA - 0x240, 0x3C3 - 0x240 };
    const ExFrames units = {
        .kind = "menu", .thing = "unit_picture", .tiles = sprite,
        .len = 0x5800, .w = 3, .h = 3, .keys = UNIT, .firsts = UNIT_AT,
        .n = 4, .pal = line2, .team = team,
        .source = "SpriteTiles $3A8-$3CB in GamePalettes line 2, P1's; P2's "
                  "in line 3, by the team masks: the order menu's pictures "
                  "(UnitMenuTiles) of the types that have one of their own; "
                  "the others show their unit's heading_0"
    };
    /* the orders whose icon isn't blank, by name (OrderInfo) */
    static const char *const ICON[9] = {
        "bdf_1sd", "af_001a", "at_101", "df_f02a", "at_101h", "ba_001c",
        "unused_11", "pw_ss10", "rp_mc02"
    };
    static const int ICON_AT[9] = { 1 * 4, 2 * 4, 3 * 4, 5 * 4, 9 * 4,
                                    10 * 4, 11 * 4, 15 * 4, 16 * 4 };
    /* (session 92) the cartridge's, then the REPAIR patch's */
    u8 all[0x800 + 4 * 32];
    memcpy(all, icons, 0x800);
    ex_repair_icon(all + 0x800);
    const ExFrames orders = {
        .kind = "menu", .thing = "order_icon", .tiles = all,
        .len = sizeof all,
        .w = 2, .h = 2, .keys = ICON, .firsts = ICON_AT, .n = 9,
        .pal = line1,
        .source = "HUDIcons in GamePalettes line 1: the order menu's icons, "
                  "by the order's name (OrderInfo); order 11 has no name and "
                  "no unit takes it. The other orders' are blank. rp_mc02 "
                  "is the REPAIR patch's (docs/repair.md), "
                  "data/repair.json's \"icon\""
    };
    return ex_write_frames(x, &units) && ex_write_frames(x, &orders);
}

/* extract_tiles. */
bool ex_tiles(HzEx *x)
{
    const u8 *pal_b  = ex_at(x, EXR_GamePalettes, 0x60);
    const u8 *mech   = ex_at(x, EXR_MechFrames, 0x8000);
    const u8 *sprite = ex_at(x, EXR_SpriteTiles, 0x5800);
    const u8 *hud    = ex_at(x, EXR_HUDTiles, 0x2000);
    const u8 *icons  = ex_at(x, EXR_HUDIcons, 0x800);
    const u8 *font   = ex_at(x, EXR_FontTiles, 0x9E0);
    const u8 *cyc_b  = ex_at(x, EXR_ColourCycles, 0x40);
    const u8 *frame  = ex_at(x, EXR_HUDFrameTiles, 4 * 40 * 2);
    if (pal_b == NULL || mech == NULL || sprite == NULL || hud == NULL
        || icons == NULL || font == NULL || cyc_b == NULL || frame == NULL) {
        return false;
    }
    u16 game[48], cycles[32];
    ex_palette_words(pal_b, 3, game);
    ex_palette_words(cyc_b, 2, cycles);
    const u16 *line1 = game, *line2 = game + 16;

    bool ok = ex_write_sprite_sheet(x, "tiles", "mech", mech, 0x8000, 0,
                                    0x400, MECH_GROUPS, COUNT(MECH_GROUPS),
                                    line2)
           && ex_write_sprite_sheet(x, "tiles", "sprites", sprite, 0x5800,
                                    0x240, 0x2C0, SPRITE_GROUPS,
                                    COUNT(SPRITE_GROUPS), line2)
           && ex_write_sprite_sheet(x, "tiles", "hud", hud, 0x2000, 0x500,
                                    0x100, HUD_GROUPS, COUNT(HUD_GROUPS),
                                    line1)
           && ex_sprite_art(x, mech, sprite, hud, line1, line2, game + 32,
                            cycles)
           && ex_write_sprite_sheet(x, "tiles", "order_icons", icons, 0x800,
                                    0, 0x40, ORDER_ICON_GROUPS,
                                    COUNT(ORDER_ICON_GROUPS), line1)
           && ex_menu_art(x, sprite, icons, line1, line2, game + 32)
           && ex_write_tile_sheet(x, "tiles/font.png", font, 0x9E0, 79,
                                  line1, 16, true)
           && ex_window_art(x, sprite, hud, font, line1)
           && ex_write_palette(x, "palettes/game.png", game, 48, 16)
           && ex_write_palette(x, "palettes/cycles.png", cycles, 32, 16);
    if (!ok) {
        return false;
    }

    ExBuf b;
    exb_init(&b);
    exb_header(&b, "The HUD strip (HUDFrameTiles): window rows 0-3, 40 "
                   "nametable words");
    exb_header(&b, "a row, in hex. Screen_InitGame writes them to the "
                   "window plane. The");
    exb_header(&b, "tiles are VRAM tile numbers: $500-$5FF tiles/hud.png, "
                   "$6B1-$6FF");
    exb_header(&b, "tiles/font.png. hud_frame.png is a picture of it; "
                   "editing it");
    exb_header(&b, "changes nothing.");
    for (u32 r = 0; r < 4; r++) {
        for (u32 c = 0; c < 40; c++) {
            exb_printf(&b, (c == 0) ? "%04X" : " %04X",
                       (unsigned)ex_w(x, EXR_HUDFrameTiles
                                         + (r * 40 + c) * 2));
        }
        exb_putc(&b, '\n');
    }
    ok = ex_write_buf(x, "screens/hud_frame.txt", &b);
    exb_free(&b);

    /* (Session 88) Its picture, as the window shows the cells: each a
     * tile of the HUD's, in palette line 1. */
    int cells[4 * 40];
    for (u32 i = 0; i < 4 * 40 && ok; i++) {
        u16 w = ex_w(x, EXR_HUDFrameTiles + i * 2);
        if ((w & 0x7FF) < 0x500 || (w & 0x7FF) > 0x5FF
            || ((w >> 13) & 3) != 1) {
            ok = ex_fail(x, "HUDFrameTiles: %04X is not a HUD tile in "
                            "line 1", (unsigned)w);
            break;
        }
        cells[i] = (int)((w & 0x7FF) - 0x500)
                 | ((w & 0x800) ? EX_ART_HFLIP : 0)
                 | ((w & 0x1000) ? EX_ART_VFLIP : 0);
    }
    return ok
        && ex_write_art(x, "screens", "hud_frame", hud, 0x2000, cells, 0, 40,
                        4, line1, 0,
                        "HUDTiles in GamePalettes line 1: Screen_InitGame, "
                        "the window (0, 0), 40 x 4 cells by HUDFrameTiles' "
                        "words (screens/hud_frame.txt), palette line 1");
}
