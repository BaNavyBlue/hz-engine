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

typedef struct Picture Picture;

/* A sprite: w x h tiles from `tile`, running down each column first.
 * (Session 89) And the frame it is drawn from (docs/hackable.md, step 3,
 * piece 4): `art`, a picture of the thing it shows -- a unit's heading,
 * a mech's frame -- or the piece of one at (art_col, art_row) tiles in it
 * (the debris), flipped as the sprite is. (Session 90) The compositor
 * draws the picture: what is drawn, its colours and the palette entry
 * each is (Picture's `entry`). The tiles stay beside it as the reference
 * until piece 7: the colour check proves the two alike. NULL: its tiles
 * alone. */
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
    const Picture *art; /* (session 89) its frame; NULL: none */
    u8  art_col, art_row;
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
    bool      lit;      /* (session 87) the glow is a colour cycle's, whose
                           pixels a picture's glow mask names */
    const Cram *art;    /* (session 87) the colour it was loaded from, in
                           the assets (shade_art); NULL: none. (Session
                           88) A picture made with the same colour there
                           (Picture's `palette`) shows its own */
    u8        count;    /* steps, applied in order */
    ShadeStep step[SHADE_STEPS];
} Shade;

/* The art's colour `c` as loaded; an effect's colour `c` (lit); (session
 * 87) the art's colour `*c` loaded from the assets' palette it is in, so a
 * picture made with that palette knows it (Shade's `art`). */
Shade shade_load(Cram c);
Shade shade_glow(Cram c);
Shade shade_art(const Cram *c);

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

#define PICTURE_PLAIN 0x10   /* (session 91) with a pixel's `entry` */

/* (Session 87) A picture: art as the screen shows it, in full colour
 * (docs/hackable.md, step 3, piece 3; PS2's Picture, build 142), loaded
 * from assets/art/<kind>/<thing>/ (src/game/assets.c). */
struct Picture {
    int  w, h;          /* pixels */
    u8  *rgba;          /* w * h * 4; alpha 0: nothing drawn there */
    u8  *slots;         /* its glow mask: w * h colours (1-15, of the
                           palette line it is drawn in) an effect writes
                           at the pixel, 0 where none does; NULL when no
                           effect touches it */
    Rgb8 palette[16];   /* (session 88) the colours it was made with (its
                           JSON's "palette", through the DAC): a pixel
                           shows its own colour while its entry holds the
                           same colour, loaded from the assets (Shade's
                           `art` and `own`, through the fades); otherwise
                           -- a line cleared, another screen's palette
                           left in it, a palette a mod changed, a glow --
                           the entry's, as its tile would */
    u8  *team;          /* (session 89) its team mask: w * h colours
                           (1-15) whose colour at the pixel is the side's,
                           the entry's in the palette line it is drawn in
                           (The owner, 2026-11-26: "one picture and a
                           team mask"), 0 where the picture's own shows;
                           NULL: none */
    u16  team_colours;  /* (session 89) the colours its thing's team masks
                           name, all its frames' (bit n: colour n): a
                           pixel drawn in one that its mask leaves out is
                           a stray (the colour check) */
    u8  *entry;         /* (session 90) w * h: the colour (1-15, of the
                           palette line it is drawn in) each pixel is, 0
                           where nothing is drawn: video_picture_entries;
                           (session 91) PICTURE_PLAIN with it where no mask
                           names the pixel and it is painted in just that
                           colour of `palette` */
    bool mod;           /* (session 90) one of its files is the mods
                           folder's (src/game/assets.c) */
};

/* (Session 90) Works out p's `entry` from the rest of it, once its pixels,
 * masks, `palette` and `team_colours` are in: where nothing is painted
 * (alpha 0) none; where a mask names a colour, that one; elsewhere the
 * colour of its palette the pixel is painted in, by value -- or, for a
 * colour the palette doesn't have, the nearest: the pixel shows as it is
 * painted while that entry holds its colour (`palette`), and fades with
 * it. The masks' colours are only the masks' to name. Two entries of one
 * colour: the first (ENDE's 7 and 12, the photos' blacks: for a picture
 * over cells the tile says which). False when out of memory. */
bool video_picture_entries(Picture *p);

/* (Session 89) A pixel a sprite's picture gave (VideoPictureFrame's
 * `pic`), beside the bindings' 1 to VIDEO_PICTURES_MAX. */
#define VIDEO_PIC_SPRITE 0xFF
#define VIDEO_PIC_BLOCK  0xFE   /* (session 91) a map block's */
#define VIDEO_PIC_PART   0xFD   /* (session 92) a sheet's part's, or a
                                   radar's dot's */

/* (Session 91) A map's blocks as pictures (docs/hackable.md, step 3, piece
 * 5), as Tiled shows them: `blocks`, one sheet, BLOCK_ACROSS blocks of 32 x
 * 32 pixels a row, each whole, its glow mask with it; `over`, where a block
 * is drawn over the units, painted too (0: under them). A map cell names
 * its block and its place in it (video_set_block), and is drawn from there.
 *
 * What moves -- the lava, the sea -- is 8 x 8 pieces: `anim`, their
 * pictures, ANIM_ACROSS a row; and the pieces, each the pictures it shows
 * in turn, one a step (video_blocks_step: every 6 frames), round again
 * after its last. A place of a block that moves names its piece in `moves`
 * (BLOCK_MOVES_H, _V: mirrored), and shows it instead of the sheet's
 * pixels, which are the piece at rest. */
#define BLOCK_COUNT     512
#define BLOCK_ACROSS    16      /* blocks a row of the sheet */
#define BLOCK_PLACES    16      /* a block's cells, 4 x 4, row by row */
#define BLOCK_SIZE      32      /* pixels */
#define ANIM_ACROSS     16      /* the moving pieces' pictures a row */
#define ANIM_PIECES_MAX 64
#define ANIM_STEPS_MAX  128

#define BLOCK_MOVES_PIECE 0x0FFF    /* the piece + 1; 0: the place is still */
#define BLOCK_MOVES_H     0x4000
#define BLOCK_MOVES_V     0x8000

typedef struct {
    u16 steps;
    u16 picture[ANIM_STEPS_MAX];
} AnimPiece;

typedef struct {
    Picture   blocks;
    u8       *over;                 /* w * h; NULL: nothing is over */
    Picture   anim;                 /* no pixels when nothing moves */
    int       piece_count;
    AnimPiece piece[ANIM_PIECES_MAX];
    u16       moves[BLOCK_COUNT * BLOCK_PLACES];
} BlockSheet;

/* (Session 87) A picture bound over the cells it was made from (PS2's
 * VideoPicture). Where cell (c, r) of the binding -- layer cell (col + c,
 * row + r), wrapping -- holds the cell word the picture was made from
 * (`word` + r * across + c, or words[r * across + c]; the priority bit
 * aside) and its tile has not changed since the binding, the compositor
 * draws the picture there: (session 90) what is drawn, its colours and
 * their entries (Picture's `entry`). The tiles stay the reference: the
 * colour check (video_colour_check) proves the picture is the tiles
 * through the palette. A pixel whose entry an effect has lit shows the
 * glow's colour, as a tile's would. */
#define VIDEO_PICTURES_MAX  32
#define VIDEO_PICTURE_NONE  0xFFFF  /* in `words`: a cell not the picture's */

/* (Session 92) Dots on a bound picture (the order menu's radar: the units
 * round the mech), each VIDEO_DOT x VIDEO_DOT pixels, a small picture of
 * its own. */
#define VIDEO_DOT           2
#define VIDEO_DOT_ROWS      8
#define VIDEO_DOT_COLS      32

typedef struct {
    const Picture *picture;
    LayerId    layer;
    s16        col, row;        /* the layer cell of its top-left pixel */
    u8         across, rows;    /* its cells */
    u16        word;            /* its first cell's word; the rest in turn */
    const u16 *words;           /* or each cell's (kept, not copied); NULL:
                                   word + n */
    bool       down;            /* (session 90) the cells in turn go down
                                   each column, as a sprite's tiles do (the
                                   order menu's unit pictures and icons) */
    u8         from_row;        /* (session 90) the picture's row of cells
                                   the binding's first is (the order menu's
                                   radar, bound two rows at a time) */
    u8         shift;           /* 0-7: each tile's pixels pushed down so
                                   many rows, the rows above clear (the
                                   title logo's slide) */
    bool       any_line;        /* (session 92) drawn in more than one palette
                                   line, as a sheet's parts are: a pixel in
                                   its picture's own colour shows its line's
                                   entry, a colour cycle's glow too with no
                                   glow mask; one painted otherwise shows
                                   its paint in every line (the order menu's
                                   radar: for some frames after its mode
                                   changes a page is still the old mode's,
                                   in the new one's line) */
    u32        stamp;           /* set by video_picture_bind */
    const Picture *dot;         /* (session 92) the dots' pictures, one
                                   after another; NULL: no dots */
    u8         dots[VIDEO_DOT_ROWS][VIDEO_DOT_COLS];   /* over the binding
                                   from its top left: 0 none, n dot[n - 1] */
} VideoPicture;

/* (Session 87) What the pictures gave a composed frame
 * (video_compose_pictures): for each pixel the binding (+ 1; 0: its colour
 * is its entry's), the picture's colour and its glow mask's colour there;
 * the pixels pictures gave, and `stray`, the pixels where a picture and
 * its tile disagree: on whether anything is drawn, or (session 90) on its
 * colour (the colour check fails a frame with any; `stray_at` the first). */
typedef struct {
    u8   pic[SCREEN_W * SCREEN_H];
    Rgb8 rgb[SCREEN_W * SCREEN_H];
    u8   slot[SCREEN_W * SCREEN_H];
    u32  pixels;
    u32  stray;
    int  stray_at;
    const char *stray_why;      /* (session 89) the first's kind */
    u32  tiles;                 /* (session 92) the pixels drawn from a
                                   tile, no picture's: none with the game's
                                   own files */
    u16  tile;                  /* the first's tile */
} VideoPictureFrame;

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
    const Picture *divider_art;

    /* (Session 87) The pictures bound over cells (VideoPicture), the
     * oldest first; and when each tile was last written, by `stamp`, a
     * count every tile write and binding moves on. */
    VideoPicture pictures[VIDEO_PICTURES_MAX];
    int          picture_count;

    /* (Session 91) The map's blocks (video_blocks; NULL: its cells are
     * drawn from their tiles), the steps its moving pieces have made, and
     * each cell's block and place: block * BLOCK_PLACES + place + 1, 0 for
     * a cell that is no map block's. For the drawing alone: in no hash. */
    const BlockSheet *blocks;
    u32          block_step;
    u16          block_at[LAYER_COUNT][PLANE_ROWS][PLANE_COLS];

    /* (Session 92) The sheet each cell is drawn from and its part of it
     * (video_set_part; NULL: none). For the drawing alone: in no hash. */
    const Picture *sheet_at[LAYER_COUNT][PLANE_ROWS][PLANE_COLS];
    u16            part_at[LAYER_COUNT][PLANE_ROWS][PLANE_COLS];

    u32          tile_stamp[VIDEO_TILES];
    u32          stamp;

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

/* (Session 91) The map's blocks from now on, at rest (kept, not copied;
 * NULL: none), and a step of what moves in them. A cell of the map: its
 * word, and the block it is a place of, `from` = block * BLOCK_PLACES +
 * place. Any other write of the cell makes it no block's; a new screen
 * (video_start_game, video_start_menus) lets go of the map. */
void video_blocks(Video *v, const BlockSheet *blocks);
void video_blocks_step(Video *v);
void video_set_block(Video *v, LayerId layer, int col, int row, u16 word,
                     u16 from);

/* (Session 92) A cell drawn from a sheet (docs/hackable.md, step 3, piece
 * 6): a picture cut in 8 x 8 parts, numbered along its rows -- a font's
 * characters, a window's corners and edges, a gauge's cells -- and the
 * part it shows, drawn as the sheet has it (`word`'s flips are its tile's
 * alone). Any other write of the cell makes it no sheet's. A sheet that
 * gave way to a mod of its tiles (no `entry`), or a part it doesn't have:
 * drawn from the tile. */
void video_set_part(Video *v, LayerId layer, int col, int row, u16 word,
                    const Picture *sheet, int part);

/* Every cell of the layer, or of `rows` rows from `row` on; (session 92)
 * those rows, one part of a sheet all over. */
void video_fill(Video *v, LayerId layer, Cell cell);
void video_fill_rows(Video *v, LayerId layer, int row, int rows, Cell cell);
void video_fill_part(Video *v, LayerId layer, int row, int rows, u16 word,
                     const Picture *sheet, int part);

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
 * are both at once: `n` colours from `first` loaded as the art's own
 * (`colours` NULL: black; (session 88) else each entry's shade knows the
 * colour it was loaded from, shade_art, so `colours` is the assets', kept);
 * one colour an effect writes. video_shades sets the colour path alone, for a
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
 * `overlay` through the DAC (black with no overlay), or (session 92) with
 * `over`, the colours it drew them in (sysmenu_draw: its letters and frame
 * are pictures); an index past the
 * Esc screen's taken as its entry in the palette's 64, as the platforms
 * always took it. */
void video_frame_colour(const Video *v, const u8 *idx,
                        const VideoPictureFrame *pics, const Cram *overlay,
                        const Rgb8 *over, Rgb8 *out);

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
/* (Session 87) With `pics` (video_compose_pictures'), a picture's pixel is
 * its own colour through its entry's shade, against the palette's the
 * same; and a frame fails where a picture and its tile disagree on drawing
 * (`stray`), where the glow mask names a colour other than the tile's,
 * and where an effect has lit the tile's entry and the mask says none. */
typedef struct {
    bool on;
    u64  frames;
    u64  differ;            /* frames with a difference */
    u64  first_frame;
    int  first_pixel, first_entry;
    Rgb8 want, got;
    const char *why;        /* (session 87) the first difference's kind */
    u64  picture_pixels;    /* (session 87) the pixels pictures gave */
    u64  picture_frames;    /* frames with any */
    u64  sprite_pixels;     /* (session 89) of them, the sprites' */
    u64  block_pixels;      /* (session 91) and the maps' */
    u64  part_pixels;       /* (session 92) and the sheets' parts' */
    u64  tile_pixels;       /* (session 92) the pixels drawn from tiles */
    u64  tile_frame;        /* the first frame with any, and the tile */
    u16  tile;
    bool said;
} VideoColourCheck;

void video_colour_check_begin(VideoColourCheck *c);    /* on: the env's */
bool video_colour_check(const Video *v, const u8 *idx,
                        const VideoPictureFrame *pics, VideoColourCheck *c);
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
 * (VIDEO_DIVIDER_TILES x VIDEO_DIVIDER_TILES of them) and palette line,
 * from its picture `art` (session 90; NULL: from its tiles);
 * or none. Only the split layout draws it. */
void video_divider(Video *v, bool on, Cell cell, const Picture *art);

/* (Session 72) Colour table n (1-15) for the sprites that name it; map
 * NULL: no table n again. */
void video_sprite_colours(Video *v, int n, const u8 map[16]);

/* (Session 87) Picture `b` bound over its cells from now on (VideoPicture):
 * in place of a binding at the same layer and cell, else added, the oldest
 * let go when VIDEO_PICTURES_MAX are bound. Refused (false) for one with no
 * picture, no cells or more cells than the picture holds. Let go of: all
 * by video_init and video_start_game (whose tiles go), and
 * video_pictures_clear. */
bool video_picture_bind(Video *v, const VideoPicture *b);
void video_pictures_clear(Video *v);

/* The frame: SCREEN_W x SCREEN_H palette indices 0..63 (line * 16 +
 * colour), the colours being video_colour's. Changes nothing. (Session 87)
 * video_compose_pictures also says what the pictures gave each pixel
 * (`pics`, NULL: nothing). */
void video_compose(const Video *v, u8 *out);
void video_compose_pictures(const Video *v, u8 *out, VideoPictureFrame *pics);

#endif /* HZ_VIDEO_H */
