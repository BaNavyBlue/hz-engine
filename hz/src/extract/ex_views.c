/* (Session 78) hz_extract.py's render_views in C (ex.h): the picture
 * nothing loads, the HUD strip's hud_frame.png (session 91: a map's
 * blocks.png was one; the game draws it now, ex_blocks.c). render_views
 * draws it from the files the steps before wrote; those files hold the
 * cartridge's bytes as they are (`make roundtrip`), so this draws from the
 * cartridge, the same picture.
 * maps/path_hints.png, hz_extract.py's own drawing of 16 arrows, is not
 * the cartridge's: it is shipped as it is. */
#include "ex.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The HUD strip as the window plane draws it: the sprites' and the HUD's
 * tiles and the font where the game puts them in VRAM, CRAM lines 1-3 the
 * game's palettes (line 0 black). */
static bool hud_frame_png(HzEx *x)
{
    const u8 *sprite = ex_at(x, EXR_SpriteTiles, 0x5800);
    const u8 *hud = ex_at(x, EXR_HUDTiles, 0x2000);
    const u8 *font = ex_at(x, EXR_FontTiles, 79 * 32);
    const u8 *pal_b = ex_at(x, EXR_GamePalettes, 0x60);
    if (sprite == NULL || hud == NULL || font == NULL || pal_b == NULL) {
        return false;
    }
    u8 *vram = calloc(0x10000, 1);
    if (vram == NULL) {
        return ex_fail(x, "out of memory");
    }
    memcpy(vram + 0x4800, sprite, 0x5800);
    memcpy(vram + 0xA000, hud, 0x2000);
    memcpy(vram + 0xD620, font, 79 * 32);
    u16 pal[64] = { 0 };
    ex_palette_words(pal_b, 3, pal + 16);

    ExCanvas c;
    bool ok = exc_new(x, &c, 320, 32);
    for (u32 r = 0; r < 4 && ok; r++) {
        for (u32 col = 0; col < 40; col++) {
            u16 e = ex_w(x, EXR_HUDFrameTiles + (r * 40 + col) * 2);
            const u8 *t = vram + (size_t)(e & 0x7FF) * 32;
            int line = (e >> 13) & 3;
            for (int y = 0; y < 8; y++) {
                for (int xx = 0; xx < 8; xx++) {
                    int sx = (e & 0x800) ? 7 - xx : xx;
                    int sy = (e & 0x1000) ? 7 - y : y;
                    u8 b = t[sy * 4 + sx / 2];
                    int v = (sx & 1) ? (b & 15) : (b >> 4);
                    c.px[(r * 8 + (u32)y) * 320 + col * 8 + (u32)xx] =
                        (u8)(line * 16 + v);
                }
            }
        }
    }
    ok = ok && exc_save(x, "screens/hud_frame.png", &c, pal, 64, false);
    exc_free(&c);
    free(vram);
    return ok;
}

/* render_views. */
bool ex_views(HzEx *x)
{
    return hud_frame_png(x);
}
