#ifndef HZ_PNG_H
#define HZ_PNG_H

#include "hz_types.h"

#include <stddef.h>

/* Indexed PNG is the asset format for everything made of pixels.
 *
 * PNG colour type 3 stores exactly what the hardware stored: a plane of
 * palette indices plus a palette. One file therefore carries both, it
 * opens in any image editor, the palette is editable in the same window
 * as the art, and the index plane loads with no unpacking and no colour
 * conversion -- `px` below is one byte per pixel (the asset loader packs
 * two to a byte, as VRAM holds tiles).
 *
 * From the PS2 port; here the file is read with hz_file_read.
 *
 * The reader is here rather than behind libpng because the headless
 * target is supposed to build anywhere. It handles colour type 3 at bit
 * depths 1, 2, 4 and 8, non-interlaced, which is what every asset here
 * is and what editors write for indexed images.
 */

#define PNG_MAX_PALETTE 256

typedef struct {
    int width, height;
    u8 *px;                        /* width * height palette indices */
    u8  pal[PNG_MAX_PALETTE][3];   /* RGB, 8 bits per channel */
    int pal_count;
} PngImage;

/* Returns false and leaves `img` zeroed on any failure, reporting why on
 * stderr. Free with png_free. */
bool png_load_indexed(PngImage *img, const char *path);
void png_free(PngImage *img);

/* (Session 87) The same, left out of the network game's id (hz_file.h):
 * a picture's glow mask, which changes nothing a network game compares. */
bool png_load_indexed_unhashed(PngImage *img, const char *path);

/* (Session 87, PS2's build 142) A picture: 8 bits a channel, row major,
 * alpha 0 nothing drawn. png_load_rgba reads colour types 6 (RGBA) and 2
 * (RGB, opaque) at depth 8, and 3 (indexed, any depth, alpha from tRNS),
 * non-interlaced -- what an editor writes for a picture -- through the
 * mods folder (hz_mods.h), and leaves it out of the network game's id:
 * the art's pictures change nothing a network game compares (the tiles
 * they stand for are in it). False, `img` zeroed and why on stderr, on
 * any failure. */
typedef struct {
    int width, height;
    u8 *rgba;                      /* width * height * 4 */
} PngRgba;

bool png_load_rgba(PngRgba *img, const char *path);
void png_rgba_free(PngRgba *img);

/* (Session 78) The reader's inflate on its own: a raw deflate stream (a
 * zip member's, method 8) into a malloc'd buffer, NULL if it is not one.
 * src/extract/ex_image.c opens a zipped cartridge image with it. */
u8 *png_inflate_raw(const u8 *in, size_t len, size_t *out_len);

#endif /* HZ_PNG_H */
