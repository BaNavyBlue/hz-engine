/* (Session 92) hz_extract.py's fonts and menu pieces as sheets of parts
 * (docs/hackable.md, step 3, piece 6), in C (ex.h): assets/art/fonts/ (the
 * game's, the options', WINNER's and the endings') and assets/art/windows/
 * (the order menu's frame, the gauges' bars, the wide screen's panels, the
 * loading screen's ground), with the order menu's radar of what is round
 * the mech and its dots. The names are the port's, a cell each. */
#include "ex.h"

#include <stdio.h>
#include <string.h>

#define COUNT(a) ((int)(sizeof (a) / sizeof (a)[0]))

/* cells[k] = first + k. */
static void in_order(int *cells, int first, int n)
{
    for (int k = 0; k < n; k++) {
        cells[k] = first + k;
    }
}

/* letter: a code that is its own letter or digit. */
static bool letter(int c)
{
    return (c >= 0x30 && c <= 0x39) || (c >= 0x41 && c <= 0x5A)
        || (c >= 0x61 && c <= 0x7A);
}

/* A letter's name, itself: a string of its own. */
static const char *letter_name(int c)
{
    static char names[128][2];
    names[c][0] = (char)c;
    return names[c];
}

/* GAME_FONT, with the letters A-Z (48 to 73) left to be filled in. */
static const char *const GAME_FONT[80] = {
    "frame top left", "frame top right", "frame bottom left",
    "frame bottom right", "frame top and bottom", "bar", "cursor",
    "cyan 1", "cyan 2", "cyan 3", "cyan 4", "cyan 5", "cyan 6", "cyan 7",
    "cyan 8", "space",
    "!", "\"", "red L", "red A", "red D", "red E", "red R", "red U", "red N",
    "red I", "red T", "red G", "radar S", "radar L", "money G", "0",
    "1", "2", "3", "4", "5", "6", "7", "8", "9", ":", ";", "<", "red =", ">",
    "cyan 9", "cyan 0",
    [74] = "[", [75] = "yen", [76] = "]", [77] = "^", [78] = "-", [79] = ""
};

/* A sheet of the HUD's tiles by their words, -1 for none, in line 1. */
static bool hud_sheet(HzEx *x, const char *thing, const u8 *hud,
                      const int *words, int across, int rows,
                      const u16 *line1, const char *const *names,
                      const char *source)
{
    int cells[40];
    for (int n = 0; n < across * rows; n++) {
        int w = words[n];
        cells[n] = (w < 0) ? -1
                 : ((w & 0x7FF) - 0x500) | ((w & 0x800) ? EX_ART_HFLIP : 0)
                   | ((w & 0x1000) ? EX_ART_VFLIP : 0);
    }
    if (names == NULL) {
        return ex_write_art(x, "windows", thing, hud, 0x2000, cells, 0,
                            across, rows, line1, 0, source);
    }
    return ex_write_sheet(x, "windows", thing, hud, 0x2000, cells, across,
                          rows, line1, 8, names, source);
}

static bool windows(HzEx *x, const u8 *hud, const u16 *line1)
{
    static const int FRAME[12] = {
        0x25FC, 0x25FD, 0x2DFC, 0x25AC,
        0x2DFE, -1,     0x25FE, 0x25AD,
        0x35FC, 0x35FD, 0x3DFC, 0x25AE
    };
    static const char *const FRAME_NAMES[12] = {
        "top left", "top", "top right", "divider top",
        "left", "", "right", "divider",
        "bottom left", "bottom", "bottom right", "divider bottom"
    };
    static const char *const GAUGE_NAMES[16] = {
        "0 of 4", "1 of 4", "2 of 4", "3 of 4", "4 of 4", "0 of 3",
        "0 of 2", "0 of 1", "1 of 3", "1 of 2", "1 of 1", "2 of 3",
        "2 of 2", "3 of 3", "0 of 0", ""
    };
    static const int SIDE[4][3] = {     /* the outside, the edge, inside */
        { 0x5D6, 0x5D9, 0x5DD }, { 0x5D7, 0x5DA, 0x5DE },
        { 0x5D8, 0x5DB, 0x5DF }, { 0x5D7, 0x5DC, 0x5FB }
    };
    static const int GROUND[1] = { 0x5FF };
    int gauge[16];
    in_order(gauge, 0x5B0, 15);
    gauge[15] = -1;
    int side[40];
    for (int n = 0; n < 40; n++) {
        const int *row = SIDE[n / 10];
        int c = n % 10;
        side[n] = (c == 0) ? row[0] : (c == 1) ? row[1]
                : (c == 8) ? row[1] | 0x800 : (c == 9) ? row[0] | 0x800
                : row[2];
    }
    return hud_sheet(x, "frame", hud, FRAME, 4, 3, line1, FRAME_NAMES,
                     "HUDTiles $5AC-$5AE and $5FC-$5FE in GamePalettes line "
                     "1, each as OrderMenu_DrawBorder flips it: the frame "
                     "round the order menu's radar and, carrying a unit, the "
                     "second round the unit, the two parted by the divider")
        && hud_sheet(x, "gauge", hud, gauge, 8, 2, line1, GAUGE_NAMES,
                     "HUDTiles $5B0-$5BE in GamePalettes line 1: a bar's "
                     "cells (HUD_QueueBar), named by the quarters of it that "
                     "are full of those the bar has there; \"0 of 0\" is past "
                     "its end")
        && hud_sheet(x, "side_panel", hud, side, 10, 4, line1, NULL,
                     "HUDTiles $5D6-$5DF and $5FB in GamePalettes line 1, by "
                     "SidePanelTiles: the panels either side of the order "
                     "menu on a wide screen, 6 times down")
        && hud_sheet(x, "loading", hud, GROUND, 1, 1, line1, NULL,
                     "HUDTiles $5FF in GamePalettes line 1: all over the "
                     "views while a game loads (Screen_InitGame)");
}

/* The order menu's radar of the units round the mech, and its dots. */
static bool radar(HzEx *x, const u8 *sprite, const u16 *line1)
{
    static const char *const SIDES[2] = { "p1", "p2" };
    static const int DOTS_AT[2] = { 0, 1 };
    u8 dots[2 * 32];
    memset(dots, 0x55, 32);             /* Radar_PlotRows' colours */
    memset(dots + 32, 0x33, 32);
    const ExFrames f = {
        .kind = "sprites", .thing = "radar_dot", .tiles = dots,
        .len = sizeof dots, .w = 1, .h = 1, .keys = SIDES,
        .firsts = DOTS_AT, .n = 2, .pal = line1, .size = 2,
        .source = "Radar_PlotRows' 2 x 2 pixels, colours 5 and 3 of "
                  "GamePalettes line 1: a side's units on the order menu's "
                  "radar of what is round the mech"
    };
    return ex_write_art(x, "radar", "blank", sprite, 0x5800, NULL,
                        0x4C0 - 0x240, 8, 8, line1, 0,
                        "SpriteTiles $4C0-$4FF in GamePalettes line 1 "
                        "(RadarBlank): the order menu's radar of the units "
                        "round the mech, before their dots "
                        "(art/sprites/radar_dot/)")
        && ex_write_frames(x, &f);
}

bool ex_window_art(HzEx *x, const u8 *sprite, const u8 *hud, const u8 *font,
                   const u16 *line1)
{
    const char *names[80];
    int cells[80];
    for (int n = 0; n < 80; n++) {
        names[n] = (n >= 48 && n < 74) ? letter_name('A' + n - 48)
                                       : GAME_FONT[n];
    }
    in_order(cells, 0, 79);
    cells[79] = -1;
    return ex_write_sheet(x, "fonts", "game", font, 0x9E0, cells, 16, 5,
                          line1, 8, names,
                          "FontTiles in GamePalettes line 1: the order "
                          "menu's text, and the Esc screen's (tiles "
                          "$6B1-$6FF)")
        && windows(x, hud, line1)
        && radar(x, sprite, line1);
}

/* MENU_PIECES: the menu font's codes that are no letter, "" for none. */
static const char *menu_piece(int c)
{
    static const struct {
        int c;
        const char *name;
    } PIECES[] = {
        { 0x3A, "frame tee down" }, { 0x3B, "frame bar" },
        { 0x3C, "frame tee up" }, { 0x3D, "frame divider left" },
        { 0x3E, "frame divider" }, { 0x3F, "frame divider right" },
        { 0x5B, "arrow" }, { 0x5C, "frame top" }, { 0x5D, "frame left" },
        { 0x5E, "frame right" }, { 0x5F, "frame bottom" },
        { 0x60, "background" }, { 0x7B, "ED" },
        { 0x7C, "frame top left" }, { 0x7D, "frame bottom left" },
        { 0x7E, "frame top right" }, { 0x7F, "frame bottom right" }
    };
    for (int k = 0; k < COUNT(PIECES); k++) {
        if (PIECES[k].c == c) {
            return PIECES[k].name;
        }
    }
    return "";
}

/* menu_font_names: its four sets of the codes from $30 on. */
bool ex_menu_font_art(HzEx *x, const u8 *font, u32 len, const u16 *pal)
{
    static const struct {
        int n;
        const char *who;
    } SETS[4] = {
        { 0x50, "" }, { 0x50, "highlight " }, { 0x30, "won " },
        { 0x30, "title " }
    };
    static char text[256][24];
    const char *names[256];
    int cells[256];
    int at = 0;
    for (int s = 0; s < 4; s++) {
        for (int c = 0x30; c < 0x30 + SETS[s].n; c++) {
            const char *name = letter(c) ? letter_name(c)
                             : (c == 0x40) ? "space"
                             : (s == 0 || (s == 1 && (c == 0x5B
                                                      || c == 0x7B)))
                                 ? menu_piece(c) : "";
            snprintf(text[at], sizeof text[at], "%s%s",
                     name[0] ? SETS[s].who : "", name);
            names[at] = text[at];
            at++;
        }
    }
    in_order(cells, 0, 256);
    return ex_write_sheet(x, "fonts", "menu", font, len, cells, 16, 16, pal,
                          8, names,
                          "RLE_MenuGfx 0 in MenuPalette line 0: the options' "
                          "text and frames, a set each for plain text, the "
                          "cursor's (highlight), maps and difficulties won, "
                          "and the headings (title); drawn in lines 0 and "
                          "1");
}

/* winner_font_names, WINNER_CELLS: its 64 characters from $30 on, each 2 x
 * 2 tiles down its columns, whole and 8 a row. */
bool ex_winner_font_art(HzEx *x, const u8 *font, u32 len, const u16 *pal)
{
    const char *names[64];
    int cells[256];
    for (int n = 0; n < 64; n++) {
        int c = 0x30 + n;
        names[n] = (c == 0x40) ? "space" : (c == 0x3A) ? ":"
                 : (c == 0x3B) ? "%"
                 : (letter(c) && c < 0x5B) ? letter_name(c) : "";
    }
    for (int n = 0; n < 256; n++) {
        int row = n / 16;
        int col = n % 16;
        cells[n] = (row / 2 * 8 + col / 2) * 4 + col % 2 * 2 + row % 2;
    }
    return ex_write_sheet(x, "fonts", "winner", font, len, cells, 16, 16,
                          pal, 16, names,
                          "RLE_WinnerFont in WinnerPalette line 2: WINNER "
                          "and the results (M_PutBigChar), a character of 2 "
                          "x 2 tiles whole; drawn in lines 0 (red), 1 "
                          "(white) and 2");
}

/* story_font_names. */
bool ex_story_font_art(HzEx *x, const u8 *font, u32 len, const u16 *pal)
{
    static const char *const PUNCT[5] = { ".", ",", "'", "\"", "!" };
    const char *names[80];
    int cells[80];
    for (int n = 0; n < 80; n++) {
        int c = 0x30 + n;
        names[n] = letter(c) ? letter_name(c) : (c == 0x40) ? "space"
                 : (c >= 0x3A && c < 0x3F) ? PUNCT[c - 0x3A] : "";
    }
    in_order(cells, 0, 80);
    return ex_write_sheet(x, "fonts", "story", font, len, cells, 16, 5, pal,
                          8, names,
                          "RLE_MenuGfx 3 in EndingTextPalette: the endings' "
                          "story and staff roll; drawn in line 0 and, a "
                          "heading of the roll, line 1");
}

void ex_repair_icon(u8 tiles[4 * 32])
{
    static const char ROWS[16][17] = {
        "8888888888888888", "8..............8", "8.........88...8",
        "8........88....8", "8........88..8.8", "8........88888.8",
        "8.......88888..8", "8......888.....8", "8.....888......8",
        "8....888.......8", "8...888........8", "8..888.........8",
        "8.888..........8", "8.88...........8", "8..............8",
        "8888888888888888"
    };
    memset(tiles, 0, 4 * 32);
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            if (ROWS[y][x] != '.') {
                int v = ROWS[y][x] - '0';
                tiles[((x >> 3) * 2 + (y >> 3)) * 32 + (y & 7) * 4
                      + ((x & 7) >> 1)] |= (u8)((x & 1) ? v : v << 4);
            }
        }
    }
}
