#ifndef HZ_VIDEO_H
#define HZ_VIDEO_H

#include "cram.h"
#include "hz_types.h"

/* The draw layer (docs/hackable.md, step 1), PS2's video.h in shape: "a
 * semantic layer, not a VDP emulation". The game says what it wants drawn
 * -- tiles, the cells of three layers, each layer's scroll, the colours,
 * the frame's sprites in screen pixels, the screen on or off -- and
 * video_compose works out the pixels. No VRAM addresses, no register
 * writes, no DMA, no sprite table: a cell is (layer, column, row), a tile
 * its number, a sprite where it is on the screen.
 *
 * What is kept from the hardware: the indexed pipeline -- 8 x 8 tiles of
 * 4-bit colours, colour 0 clear, four palette lines of 16 -- because the
 * game's fades and colour cycles are arithmetic on palette entries, as
 * PS2's are; and tile numbers, which the art keeps until step 3 (pictures).
 *
 * The layers, back to front (with each cell's priority, as PS2's):
 *   LAYER_B  a scrolled layer: view B in a split game; the menus' picture
 *   LAYER_A  a scrolled layer: view A (the whole view in a wide game)
 *   LAYER_W  a fixed layer, never scrolled, shown instead of layer A where
 *            the screen's layout puts it: the HUD strip over a game (and in
 *            a split game the whole of view B's side, where its cells are
 *            clear and let layer B through); every menu screen in front
 * and the sprites among them by priority: B low, A or W low, sprites low,
 * B high, A or W high, sprites high.
 *
 * The screen of a split game: the HUD strip (the top 32 lines), view A on
 * the left (144 pixels), the divider (32 pixels, in front of both views'
 * edges and every sprite: video_divider) and view B on the right (144). */

#define SCREEN_W    320
#define SCREEN_H    224
#define TILE_W      8
#define TILE_H      8
#define TILE_BYTES  32      /* a tile as the game's data packs it */
#define VIDEO_TILES 2048    /* tile numbers 0-$7FF */
#define PLANE_COLS  64
#define PLANE_ROWS  32
#define VIDEO_COLOURS 64    /* four palette lines of 16 */

#define VIDEO_HUD_LINES   32    /* the HUD strip: the window's top 4 rows */
#define VIDEO_SPLIT_COLS  18    /* split: the window from column 18 (x 144) */

/* (Session 81) The frame's sprites: as many as the game pushes, each drawn
 * on every line it covers. The cartridge's limits are gone (80 a frame,
 * 20 and 320 of their pixels a line, a sprite at x -128 ending its line):
 * The owner, "We can do away with stock flicker behavior we're not
 * making an emulator" (docs/hackable.md, open question 2). */

/* The divider of a split game: x 144, 32 pixels wide, from line 32 down,
 * a 32 x 32 picture (4 x 4 tiles from its cell's tile, down each column
 * first, as a sprite's) one under another. */
#define VIDEO_DIVIDER_X     144
#define VIDEO_DIVIDER_TILES 4

typedef enum {
    LAYER_B = 0,
    LAYER_A = 1,
    LAYER_W = 2,
    LAYER_COUNT
} LayerId;

typedef struct {
    u16 tile;           /* 0-$7FF */
    u8  pal    : 2;     /* palette line */
    u8  prio   : 1;     /* in front of the sprites without it */
    u8  flip_h : 1;
    u8  flip_v : 1;
} Cell;

/* A sprite: w x h tiles from `tile`, running down each column first. */
typedef struct {
    s16 x, y;           /* screen pixels, its top left */
    u16 tile;
    u8  w, h;           /* in tiles, 1-4 */
    u8  pal    : 2;
    u8  prio   : 1;
    u8  flip_h : 1;
    u8  flip_v : 1;
    u8  colours;        /* (session 72) the colour table its pixels go
                           through (video_sprite_colours); 0: none */
} Sprite;

/* (Session 85) The colour path (docs/hackable.md, step 3, piece 1), PS2's
 * in purpose: each palette entry's colour as what the game means by it --
 * the art's own colour as loaded, a colour an effect writes (a colour
 * cycle: a glow), or the art's colour under the game's fades, worked out
 * as colour maths on the art's colour -- kept beside the palette and never
 * read from it. While the art is indexed, an entry's shade gives the
 * colour of every pixel drawn with it; once the art is pictures, the same
 * steps work on each picture pixel's own colour. On the ladder's levels
 * each step is the game's palette arithmetic exactly, so the colour plane
 * equals the palette through the DAC (video_colour_check proves it on
 * every frame the checks compose). */
typedef enum {
    SHADE_DARKEN = 1,   /* M_PaletteApplyFade: `amount` = m_fade_level / 2;
                           each channel ceil(amount / 2) levels down, to 0 */
    SHADE_TOWARD,       /* M_PaletteStepToTarget, `amount` times: each
                           channel a level from `from` towards the colour */
    SHADE_MAP_IN,       /* Palette_FadeInMap's first `amount` steps, from
                           black: towards the colour + 2 levels (never past
                           7), then the colour; `first` for colour 0, whose
                           overshoot lasts 2 steps instead of 8 */
    SHADE_MAP_OUT       /* Game_Over's fade: `amount` levels down, to 0 */
} ShadeKind;

#define SHADE_STEPS 3

typedef struct {
    u8   kind;          /* ShadeKind; 0: none */
    u8   amount;
    bool first;
    Rgb8 from;
} ShadeStep;

typedef struct {
    Rgb8      own;      /* the art's colour as loaded; a glow's colour */
    bool      glow;     /* an effect's colour, in place of the art's (the
                           steps after still work on it) */
    u8        count;    /* steps, applied in order */
    ShadeStep step[SHADE_STEPS];
} Shade;

/* The art's colour `c` as loaded; an effect's colour `c`. */
Shade shade_load(Cram c);
Shade shade_glow(Cram c);

/* `s` with one more step of `kind` (`amount` 1, or 1 more where its last
 * step is already `kind` with the same `first` and `from`); false when it
 * has SHADE_STEPS already (left as it was: the colour check shows it). */
bool shade_add(Shade *s, ShadeKind kind, bool first, Rgb8 from);

/* `s` with a step of `kind` and `amount` (a fade's level), after its
 * own; false when full. */
bool shade_add_amount(Shade *s, ShadeKind kind, u8 amount);

/* What the shade shows: the art's colour (`colour`, a picture pixel's
 * own; `s->own`, an entry's), or a glow's in its place, through the
 * steps. */
Rgb8 shade_colour(const Shade *s);
Rgb8 shade_apply(const Shade *s, Rgb8 colour);

/* The screen's layout: which screen the layers make. */
typedef enum {
    VIDEO_GAME_SPLIT = 0,   /* the HUD strip; view A left, view B right */
    VIDEO_GAME_WIDE,        /* the HUD strip; one view */
    VIDEO_MENUS             /* layer W over layer B, the whole screen */
} VideoLayout;

/* (For the checks) What the layer was asked to change, told to a watcher
 * as it happens (video_watch): tools/video_vdp.c lays it out as the
 * cartridge's VRAM, so the checks against the original keep comparing
 * memory. The game never sets one. */
typedef enum {
    VIDEO_DID_START_GAME,       /* flag: split */
    VIDEO_DID_START_MENUS,
    VIDEO_DID_DISPLAY,          /* flag: on */
    VIDEO_DID_TILES,            /* first, count, packed */
    VIDEO_DID_CLEAR_TILES,      /* first, count */
    VIDEO_DID_COPY_TILE,        /* first (to), from */
    VIDEO_DID_CELL,             /* layer, col, row, word */
    VIDEO_DID_SCROLL,           /* layer, x, y */
    VIDEO_DID_COLOUR            /* index, colour */
} VideoDid;

typedef struct {
    VideoDid   what;
    bool       flag;
    LayerId    layer;
    int        col, row;
    u16        word;
    u16        first, from;
    u32        count;
    const u8  *packed;
    int        x, y;
    int        index;
    Cram       colour;
} VideoChange;

typedef struct Video Video;

typedef struct {
    void (*changed)(void *user, const Video *v, const VideoChange *c);
    void *user;
} VideoWatch;

struct Video {
    VideoLayout layout;
    bool        display;                    /* the screen on */
    u8   tiles[VIDEO_TILES][TILE_BYTES];    /* packed, as loaded */
    u16  cells[LAYER_COUNT][PLANE_ROWS][PLANE_COLS];   /* cell words */
    s16  scroll_x[LAYER_COUNT];             /* layers B and A */
    s16  scroll_y[LAYER_COUNT];
    Cram colours[VIDEO_COLOURS];
    Shade shades[VIDEO_COLOURS];            /* (session 85) the colour path */

    /* The frame's sprites, the first on top. The screen's come first (the
     * loading screen's walk), then from `game_at` on the game's, which the
     * HUD strip can hold back: `held`, not drawn from the top of the
     * frame; `back_at`, drawn again from that line of the next frame
     * composed (and every line after it). Heap memory, grown as pushed and
     * kept by video_init (as `behind`). */
    Sprite *sprite;
    int    sprite_count;
    int    sprite_cap;
    int    game_at;
    bool   held;
    int    back_at;                         /* -1: none */

    /* (Session 61) UNITS' units: behind every other sprite, with no
     * limit, on the lines the game's sprites are drawn on. Heap memory,
     * kept by the layouts' starts. */
    Sprite *behind;
    u32     behind_count;
    u32     behind_cap;

    /* (Session 72) The repair truck's colour tables: table n (1-15) turns
     * a sprite's colour c into sprite_colours[n][c] (0: not drawn), while
     * bit n of sprite_colours_on is set. */
    u8   sprite_colours[16][16];
    u16  sprite_colours_on;

    /* (Session 81) The split game's divider (video_divider): its cell (the
     * first tile, its palette line), while `divider` is set. */
    bool divider;
    Cell divider_cell;

    const VideoWatch *watch;
};

/* The cell a packed cell word stands for, as the game's data keeps cells
 * (the maps' blocks, the HUD's frame, the menus' characters): tile in bits
 * 0-10, flips in 11 and 12, the palette line in 13-14, priority in 15. And
 * back. */
Cell cell_from_word(u16 w);
u16  cell_word(Cell c);

/* Everything clear, the game's split layout, the screen off; the sprites'
 * heap memory kept. */
void video_init(Video *v);

/* (For the checks) The watcher told of every change from now on; NULL:
 * none. */
void video_watch(Video *v, const VideoWatch *w);

/* A screen's layout, everything on it cleared: the tiles, the layers'
 * cells and scroll, the colours black, the sprites, the divider, the
 * screen off. The game's: the backdrop is colour 0 of line 2. */
void video_start_game(Video *v, bool split);

/* The menus' layout (M_VDPInit), nothing cleared but the sprites and the
 * divider, the screen off; the backdrop colour 0 of line 0. */
void video_start_menus(Video *v);

/* The screen on (the layers drawn) or off (the backdrop alone). */
void video_display(Video *v, bool on);

/* `count` tiles from tile `first` on (the numbers wrap at VIDEO_TILES),
 * from the game's packed tile data: 32 bytes a tile, two pixels a byte
 * (the left one in the high nibble), a row of four bytes after another. */
void video_load_tiles(Video *v, u16 first, const u8 *packed, u32 count);

/* Tiles `first` to `first + count - 1` clear. */
void video_clear_tiles(Video *v, u16 first, u32 count);

/* Tile `from`'s pixels into tile `to`. */
void video_copy_tile(Video *v, u16 to, u16 from);

/* One cell; column and row wrap round the layer's 64 x 32. */
void video_set_tile(Video *v, LayerId layer, int col, int row, Cell cell);
void video_set_word(Video *v, LayerId layer, int col, int row, u16 word);
Cell video_cell(const Video *v, LayerId layer, int col, int row);

/* Every cell of the layer, or of `rows` rows from `row` on. */
void video_fill(Video *v, LayerId layer, Cell cell);
void video_fill_rows(Video *v, LayerId layer, int row, int rows, Cell cell);

/* Layer A's or B's scroll: the layer's pixel (x + sx, y + sy) at screen
 * pixel (x, y), wrapping round its 512 x 256. */
void video_scroll(Video *v, LayerId layer, int sx, int sy);

/* Colour `index` (line * 16 + colour) of the palette, a 9-bit colour as
 * the game's palettes hold them (0000 BBB0 GGG0 RRR0); `n` from `first`. */
void video_set_colour(Video *v, int index, Cram colour);
void video_set_colours(Video *v, int first, const Cram *colours, int n);
Cram video_colour(const Video *v, int index);

/* (Session 85) The colour path's writes. video_set_colour(s) writes the
 * palette alone; every palette write the game makes comes with its shade,
 * so a write left without one shows in the colour check. Loads and glows
 * are both at once: `n` colours from `first` loaded as the art's own; one
 * colour an effect writes (`colours` NULL: black). video_shades sets the colour path alone, for a
 * palette written with video_set_colours from a copy whose shades the
 * caller keeps (the map's palette, the menus' m_palette). */
void video_load_colours(Video *v, int first, const Cram *colours, int n);
void video_glow(Video *v, int index, Cram colour);
void video_shades(Video *v, int first, const Shade *shades, int n);

/* The Esc screen's colours (src/game/sysmenu.c): frame indices
 * OVERLAY_BASE + 0..15, drawn over a composed frame (which video_compose
 * leaves below VIDEO_COLOURS) with colours of their own, 16 CRAM words
 * beside the palette, so nothing the game drew changes colour while the
 * menu is up. (Platform.h's until session 86.) */
#define OVERLAY_BASE    VIDEO_COLOURS
#define OVERLAY_COLOURS 16

/* (Session 86) A frame's colour plane, what the platforms show
 * (docs/hackable.md, step 3, piece 2): the game's pixels the colours their
 * entries' shades show (session 85's video_compose_colour, which this
 * replaces), the Esc screen's their colours in
 * `overlay` through the DAC (black with no overlay); an index past the
 * Esc screen's taken as its entry in the palette's 64, as the platforms
 * always took it. */
void video_frame_colour(const Video *v, const u8 *idx, const Cram *overlay,
                        Rgb8 *out);

/* (Session 86) The palette path's colours of the same frame: each pixel
 * its entry in `cram` (the palette's 64) or `overlay` through the DAC
 * ladder -- what the platforms drew until session 86, and draw again with
 * HZ_DRAW=palette (video_draw_palette). The colour check proves the two
 * alike. */
void video_frame_palette(const u8 *idx, const Cram *cram, const Cram *overlay,
                         Rgb8 *out);

/* (Session 86) HZ_DRAW=palette: the platforms draw the palette path's
 * colours (video_frame_palette) instead of the colour plane. Read once. */
bool video_draw_palette(void);

/* (Session 85, for the checks) HZ_COLOUR_CHECK set (not 0): every frame
 * a tool composes, its colour plane against the palette's colours through
 * the DAC, pixel by pixel. video_colour_check returns false on the first
 * frame that differs (the tool reports it and stops); video_colour_report
 * prints a line on stderr -- the frames checked, or the first difference
 * -- once, and returns false when a frame differed. Off: both do
 * nothing. */
typedef struct {
    bool on;
    u64  frames;
    u64  differ;            /* frames with a difference */
    u64  first_frame;
    int  first_pixel, first_entry;
    Rgb8 want, got;
    bool said;
} VideoColourCheck;

void video_colour_check_begin(VideoColourCheck *c);    /* on: the env's */
bool video_colour_check(const Video *v, const u8 *idx, VideoColourCheck *c);
bool video_colour_report(VideoColourCheck *c, const char *who);

/* The frame's sprites, from the first (on top): begun empty, the screen's
 * pushed, then video_sprites_game, then the game's. A push is refused
 * (false) only when no memory is left. The list stays until it is begun
 * again. */
void video_sprites_begin(Video *v);
bool video_sprite_push(Video *v, const Sprite *s);
void video_sprites_game(Video *v);

/* The HUD strip and the game's sprites: held back (not drawn from the top
 * of the frame) or not; let back from screen line `line` of the next
 * frame composed, and from the frame after on every line. */
void video_sprites_hold(Video *v, bool held);
void video_sprites_back(Video *v, int line);

/* The frame has been shown (or would have been): a sprites_back is in
 * full effect from here. The game's hand-over calls it after the host
 * has had the frame. */
void video_frame_done(Video *v);

/* (Session 61) UNITS' units, drawn behind every other sprite (copied;
 * none: n 0). */
void video_sprites_behind(Video *v, const Sprite *s, u32 n);

/* (Session 81) The split game's divider, in front of everything at
 * VIDEO_DIVIDER_X from the HUD strip down, drawn with `cell`'s tile on
 * (VIDEO_DIVIDER_TILES x VIDEO_DIVIDER_TILES of them) and palette line;
 * or none. Only the split layout draws it. */
void video_divider(Video *v, bool on, Cell cell);

/* (Session 72) Colour table n (1-15) for the sprites that name it; map
 * NULL: no table n again. */
void video_sprite_colours(Video *v, int n, const u8 map[16]);

/* The frame: SCREEN_W x SCREEN_H palette indices 0..63 (line * 16 +
 * colour), the colours being video_colour's. Changes nothing. */
void video_compose(const Video *v, u8 *out);

#endif /* HZ_VIDEO_H */
