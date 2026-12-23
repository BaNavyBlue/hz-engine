#include "game.h"
#include "tables.h"

/* What moves on the map, and its cycling colours.
 *
 * The lava and the sea are 8 x 8 pieces of the map's blocks, each showing
 * its pictures in turn (assets/maps/N/anim.png, blocks.json; video.h's
 * BlockSheet): a step every 6 frames, on every map a colour cycle with it.
 * (Session 95) The cartridge animates tiles: 32 records a map (v_anim_
 * tiles) name a tile and those whose pictures it shows, and Map_AnimTiles
 * Update and Map_AnimTilesUpload copy them in VRAM. The block pictures
 * hold what comes of it (docs/hackable.md, step 3, piece 5), and the port
 * of the copying is the checks' now: tools/old_tiles.c, against the
 * original's code (make anim), and the pictures against that (make
 * artcheck). */

/* The frames both halves run on, v_unit_ai_group 0 or 6: UnitAI_Update has
 * just stepped it, so these are the frames after groups $B and 5, the two
 * that run no units. */
static bool anim_frame(const HzGame *g)
{
    return g->unit_ai_group == 0 || g->unit_ai_group == 6;
}

/* Map_AnimTilesUpload ($5812), from Game_FrameLoop after VDP_WaitVBlank,
 * with the display off (after Map_FlushScroll and OrderMenu_UpdateBoth):
 * what moves goes on a step; the screen stays off. Then each colour
 * cycle's counter + 1, and its ColourCycles colour (& $F, assets/palettes/
 * cycles.png) into its palette entry (ColourCycleCRAM). */
void map_animate(HzGame *g)
{
    if (!anim_frame(g)) {
        return;
    }
    Video *v = g->video;
    video_blocks_step(v);           /* (session 91) */
    video_display(v, false);
    for (int k = 0; k < 2; k++) {
        g->colour_cycle[k] = (u16)(g->colour_cycle[k] + 1);
        /* ColourCycleCRAM's commands name the colours by their CRAM
         * address: line 0's colours 2 and $B. */
        int entry = (int)((COLOUR_CYCLE_CRAM[k] >> 17) & 0x3F);
        video_glow(v, entry,
                   g->assets->colour_cycles[k][g->colour_cycle[k] & 0x0F]);
    }
}
