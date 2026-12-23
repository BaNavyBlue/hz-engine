#ifndef HZ_VIDEO_VDP_H
#define HZ_VIDEO_VDP_H

#include "../src/core/video.h"
#include "hz_vdp.h"

#include <stdio.h>

/* (Half B of docs/hackable.md's step 1) The checks against the original
 * compare the cartridge's video memory, frame by frame; the game keeps
 * none since half B (src/core/video.h). This is the bridge, for the
 * checks alone: a watcher on the draw layer that lays each change out in
 * a Vdp as the 68k's writes did (half A's video.c, moved here) -- the
 * layers' cells and the scroll where VDP_Init's or M_VDPInit's registers
 * put them, the colours in CRAM -- so a check still sees the original's
 * cells, scroll, CRAM, VSRAM and registers 0-18.
 *
 * Not the tiles (session 95): the game draws pictures and has none (docs/
 * hackable.md, step 3, piece 7). What they show is compared as it is seen,
 * the drawn screen (video_vdp_screen_crc). The VRAM a check compares is the
 * cells' and the scroll's (video_vdp_cells: where the registers put them),
 * and of those not what tiles were written into last: the order menu keeps
 * its radar's in cells nothing shows (video_note_tiles). The rest is taken
 * as 0, by the same rule on the original's side (tools/hzlayer.py).
 *
 * Nor the sprites: the cartridge's sprite table (its links, the window the
 * multiplexer chose, the DMA) has no place in the layer, which keeps the
 * frame's sprites in screen pixels. A check compares them as they are
 * drawn (video_sprites_crc). */

/* The cartridge's VRAM, as VDP_Init's registers and Game_LoadMap's uploads
 * lay it out (the menus': M_VDPInit's planes at $E000 and $F000, the
 * scroll at $DC00, the sprites at $D800). */
#define VRAM_PLANE_A       0xC000u  /* view A */
#define VRAM_SPRITES       0xD000u  /* the sprite table */
#define VRAM_HSCROLL       0xD400u  /* full-screen: A at +0, B at +2 */
#define VRAM_PLANE_B       0xE000u  /* view B */
#define VRAM_WINDOW        0xF000u  /* the HUD strip (and the split's mask) */
#define VRAM_MENU_SPRITES  0xD800u
#define VRAM_MENU_HSCROLL  0xDC00u
#define VRAM_CELLS         0x1000u  /* bytes: a plane's 64 x 32 cells */

typedef struct {
    Vdp        *vdp;
    VideoLayout layout;
    VideoWatch  watch;
    u8          tile[VDP_VRAM_SIZE];    /* 1: a tile's byte, written over
                                           a cell's */
} VideoVdp;

/* From now on every change to `video` is written to `vdp` too, as it is
 * (a check may have filled it with noise first). */
void video_vdp_watch(VideoVdp *w, Video *video, Vdp *vdp);

/* Whether VRAM byte `addr` is a cell's or the scroll's, as register 5 has
 * it: the game's screen, a menu's, or neither (before the first). */
bool video_vdp_cells(const Vdp *vdp, u32 addr);

/* CRC-32 of the VRAM a check compares: every other byte as 0. */
u32 video_vdp_vram_crc(const VideoVdp *w);

/* The same VRAM, into `out` (a dump for naming a difference). */
void video_vdp_vram(const VideoVdp *w, u8 out[VDP_VRAM_SIZE]);

/* CRC-32 of the frame's sprites as they are drawn: each sprite of the
 * list, in order, that has a line on the screen at or below the first
 * its group is drawn from (the game's: 0, or VIDEO_HUD_LINES while the HUD
 * strip holds them back; while held and not let back, none) -- its x and
 * y (big-endian s16), w, h, its cell word (tile, flips, line, priority,
 * big-endian), its colour table and that first line (big-endian u16). */
u32 video_sprites_crc(const Video *v);

/* The same, as text, a line a sprite (for naming a difference). */
void video_sprites_print(const Video *v, FILE *f);

u32 video_vdp_crc32(const u8 *p, size_t n);

/* (Session 94) The frame the port shows, in colour (video_frame_colour), 3
 * bytes a pixel; and its CRC-32, held to the original's screen drawn from
 * its own video memory (tools/hzscreen.py). */
void video_vdp_screen(const Video *v, u8 out[SCREEN_W * SCREEN_H * 3]);
u32 video_vdp_screen_crc(const Video *v);

/* A frame as the checks against the original print it (hz_demo's,
 * hz_front's, hz_gameend's F lines after the frame's number): the VRAM's
 * CRC (video_vdp_vram_crc), CRAM, VSRAM's CRC, the 24 registers, the
 * sprites' CRC (video_sprites_crc) and the screen's (session 94). */
void video_vdp_frame_line(const VideoVdp *w, const Video *v, FILE *f);

#endif /* HZ_VIDEO_VDP_H */
