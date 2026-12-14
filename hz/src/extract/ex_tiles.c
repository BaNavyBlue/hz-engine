/* (Session 78) hz_extract.py's extract_tiles in C (ex.h): the sprite
 * sheets (mech, sprites, hud, order icons) with their JSON, the font, the
 * game's palettes and colour cycles, and the HUD strip's nametable. The
 * groups are hz_extract.py's: the port's names for the tiles. */
#include "ex.h"

#include <stdio.h>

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

/* (Session 89) extract_sprite_art: the units', the mech's and the
 * blasts' frames as pictures (art/units/, art/sprites/), made in P1's
 * palette line (2), each with its team mask: the colours P2's line (3)
 * gives instead (team_colours). */
static bool ex_sprite_art(HzEx *x, const u8 *mech, const u8 *sprite,
                          const u8 *hud, const u16 *line1, const u16 *line2,
                          const u16 *line3)
{
    u16 team = 0;
    for (int c = 1; c < 16; c++) {
        if (line2[c] != line3[c]) {
            team |= (u16)(1u << c);
        }
    }
    char names[64][24];
    const char *keys[64];
    int firsts[64];
    for (int i = 0; i < 64; i++) {
        keys[i] = names[i];
    }
    char source[512];
    bool ok = true;
    for (int u = 0; u < COUNT(UNIT_ART) && ok; u++) {
        int size = UNIT_ART[u].w * UNIT_ART[u].h;
        for (int d = 0; d < 5; d++) {
            snprintf(names[d], sizeof names[d], "heading_%d", d);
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
        ok = ex_write_frames(x, "units", UNIT_ART[u].thing, sprite, 0x5800,
                             UNIT_ART[u].w, UNIT_ART[u].h, keys, firsts, 5,
                             line2, team, source);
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
    ok = ok
      && ex_write_frames(x, "units", "infantry", sprite, 0x5800, 2, 2, keys,
                         firsts, 48, line2, team,
                         "SpriteTiles $400-$4BF in GamePalettes line 2, "
                         "P1's; P2's in line 3, by the team masks. "
                         "heading_N: INFANTRY aiming at heading N ($400 + "
                         "4N); heading_N_step: the other step of its walk "
                         "($440 + 4N), every other tick while it moves; "
                         "dying_N: N = 15 - its HP, as it dies ($480 + 4N)");
    for (int f = 0; f < 64; f++) {
        snprintf(names[f], sizeof names[f], "%02X", (unsigned)f);
        firsts[f] = f * 16;
    }
    ok = ok
      && ex_write_frames(x, "sprites", "mech", mech, 0x8000, 4, 4, keys,
                         firsts, 64, line2, team,
                         "MechFrames in GamePalettes line 2, P1's (tiles "
                         "$200); P2's in line 3 (tiles $210), by the team "
                         "masks. Frames $00-$2F the robot, $30-$39 the jet, "
                         "$3A-$3F transforming (the mech's frame, "
                         "mech_frame); a destroyed mech's debris is its "
                         "frame in 16 pieces, a tile each");
    for (int n = 0; n < 6; n++) {
        snprintf(names[n], sizeof names[n], "%d", n);
        firsts[n] = 0x10 + n * 9;
    }
    ok = ok
      && ex_write_frames(x, "sprites", "explosion", hud, 0x2000, 3, 3, keys,
                         firsts, 6, line1, 0,
                         "HUDTiles $510-$545 in GamePalettes line 1: a unit "
                         "destroyed (ExplosionFrames, data/units.json's "
                         "\"explosion_frames\": by 15 - its HP)");
    int cells[16];
    for (int n = 0; n < 16; n++) {
        cells[n] = 0x70 + (n % 4) * 4 + n / 4;
    }
    return ok
        && ex_write_art(x, "sprites", "jet_shadow", hud, 0x2000, cells, 0, 4,
                        4, line1, 0,
                        "HUDTiles $570-$57F in GamePalettes line 1: a jet's "
                        "shadow (Sprites_DrawMechJet), its altitude to the "
                        "right of the jet");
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
           && ex_sprite_art(x, mech, sprite, hud, line1, line2, game + 32)
           && ex_write_sprite_sheet(x, "tiles", "order_icons", icons, 0x800,
                                    0, 0x40, ORDER_ICON_GROUPS,
                                    COUNT(ORDER_ICON_GROUPS), line1)
           && ex_write_tile_sheet(x, "tiles/font.png", font, 0x9E0, 79,
                                  line1, 16, true)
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
