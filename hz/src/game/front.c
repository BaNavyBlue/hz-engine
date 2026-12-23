/* The menu module's helpers ($56490-$573FF) and MenuModule_Title's flow
 * (Menu_TitleFlow, $53028): what title.c and options.c draw and wait
 * with. See front.h. */

#include "front.h"
#include "tables.h"

#include <string.h>

/* -- the screen ----------------------------------------------------------- */

void front_put(HzGame *g, LayerId layer, int col, int row, u16 word)
{
    int at = (row * PLANE_COLS + col) & (PLANE_COLS * PLANE_ROWS - 1);
    video_set_word(g->video, layer, at % PLANE_COLS, at / PLANE_COLS, word);
}

void front_put_part(HzGame *g, LayerId layer, int col, int row, u16 word,
                    const Picture *sheet, int part)
{
    int at = (row * PLANE_COLS + col) & (PLANE_COLS * PLANE_ROWS - 1);
    video_set_part(g->video, layer, at % PLANE_COLS, at / PLANE_COLS, word,
                   sheet, part);
}

void front_picture(HzGame *g, LayerId layer, int col, int row, u16 first,
                   int across, int rows)
{
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < across; c++) {
            front_put(g, layer, col + c, row + r, first++);
        }
    }
}

static void bind(HzGame *g, const Picture *p, LayerId layer, int col, int row,
                 u16 word, const u16 *words, int across, int rows, int shift)
{
    VideoPicture b;
    memset(&b, 0, sizeof b);
    b.picture = p;
    b.layer = layer;
    b.col = (s16)col;
    b.row = (s16)row;
    b.across = (u8)across;
    b.rows = (u8)rows;
    b.word = word;
    b.words = words;
    b.shift = (u8)shift;
    video_picture_bind(g->video, &b);
}

void front_bind(HzGame *g, const Picture *p, LayerId layer, int col, int row,
                u16 first, int across, int rows, int shift)
{
    bind(g, p, layer, col, row, first, NULL, across, rows, shift);
}

void front_bind_cells(HzGame *g, const Picture *p, LayerId layer, int col,
                      int row, const u16 *words, int across, int rows)
{
    bind(g, p, layer, col, row, 0, words, across, rows, 0);
}

void front_fill(HzGame *g, LayerId layer, int row, int rows, u16 word)
{
    video_fill_rows(g->video, layer, row, rows, cell_from_word(word));
}

/* The menus' screen on or off (M_DisplayOn, $565DC; M_DisplayOff,
 * $565F6: m_vdp_reg1's b6, then the VDP's): off, their waits for a frame
 * make none. */
void front_display_on(HzGame *g)
{
    g->front.screen_on = true;
    video_display(g->video, true);
}

void front_display_off(HzGame *g)
{
    g->front.screen_on = false;
    video_display(g->video, false);
}

/* M_Init ($5300C): the game's frame work held (interrupts masked; the
 * menus have none of their own); M_VDPInit (the menus' layout, the screen
 * off); m_palette cleared and uploaded. */
void front_init(HzGame *g)
{
    g->frame_work_on = false;
    video_start_menus(g->video);
    front_display_off(g);
    front_palette_load(g, 0, NULL, 64);
    front_upload_palette(g);
}

/* M_ResetScroll ($5679C): both planes' H and V scroll 0, and
 * m_scroll_x_b/y_b (the game end's). */
void front_reset_scroll(HzGame *g)
{
    g->front.scroll_x_b = 0;
    g->front.scroll_y_b = 0;
    video_scroll(g->video, LAYER_A, 0, 0);
    video_scroll(g->video, LAYER_B, 0, 0);
}

/* M_ApplyScroll ($567EC): m_scroll_x_b / m_scroll_y_b to layer B (the
 * 68k's H scroll word is m_scroll_x_b itself: layer pixel x - it shows at
 * screen x). */
void front_apply_scroll(HzGame *g)
{
    video_scroll(g->video, LAYER_B, -g->front.scroll_x_b,
                 g->front.scroll_y_b);
}

/* M_ClearSprites ($56816): m_sprites cleared and its 80 sprites uploaded
 * to $D800 (all zero: one 8 x 8 sprite off the top, linking nowhere):
 * the frame has no sprites. */
void front_clear_sprites(HzGame *g)
{
    video_sprites_begin(g->video);
}

/* M_ClearPlanes ($5684E): layer B and the window filled with the
 * background tile ($30, palette 0), with the display off for it -- after
 * waiting for the frame if it was on. (Session 80) After the frame, a
 * step's HZ_RUN_FRAME. (Session 95) The pictures over their cells are let
 * go of: the next screen's tiles go where theirs were. */
void front_clear_planes_after(HzGame *g)
{
    front_display_off(g);
    video_pictures_clear(g->video);
    front_fill(g, LAYER_B, 0, PLANE_ROWS, 0x0030);
    front_fill(g, LAYER_W, 0, PLANE_ROWS, 0x0030);
    front_display_on(g);
}

/* M_BlankPlanes ($530C0): layer B and the window filled with $26BE --
 * palette 1, tile $6BE, which is blank (Title_DrawLogo clears it, and the
 * logo's last tile, copied there by the slide, is blank too) -- and
 * (session 95) the pictures over their cells let go of. */
void front_blank_planes(HzGame *g)
{
    video_pictures_clear(g->video);
    front_fill(g, LAYER_B, 0, PLANE_ROWS, 0x26BE);
    front_fill(g, LAYER_W, 0, PLANE_ROWS, 0x26BE);
}

/* -- frames and pads ----------------------------------------------------- */

/* M_WaitVBlank ($5651C), M_WaitVBlankIfOn, M_WaitVBlankEndIfOn: each
 * polls the VDP's status for one VBlank, the "if on" ones only with the
 * display on. M_WaitVBlank is only called with the display on (with it
 * off the status reads as VBlank throughout, and its wait for the flag to
 * clear would never end). */
bool front_frame_shown(const HzGame *g)
{
    return g->front.screen_on && !g->quit;
}

/* M_ReadJoypads ($568BA): both pads OR'd, active high, into a word whose
 * high byte is $FF (the 68k's not.w of a byte); then the presses: the
 * bits set now and not at the last read. (The 68k leaves the word at
 * v_joypad1, clobbering both pad bytes the game reads; Game_Start clears
 * them.) The first read after M_Init... sees $FF in the high byte as new:
 * nothing tests those bits. */
u16 front_read_pads(HzGame *g)
{
    u8 b = 0;
    for (int p = 0; p < 2; p++) {
        const HzPad *pad = &g->pad_in[p];
        b |= (u8)((pad->up ? HZ_PAD_UP : 0) | (pad->down ? HZ_PAD_DOWN : 0)
                  | (pad->left ? HZ_PAD_LEFT : 0)
                  | (pad->right ? HZ_PAD_RIGHT : 0)
                  | (pad->b ? HZ_PAD_B : 0) | (pad->c ? HZ_PAD_C : 0)
                  | (pad->a ? HZ_PAD_A : 0)
                  | (pad->start ? HZ_PAD_START : 0));
    }
    HzFront *f = &g->front;
    u16 now = (u16)(0xFF00 | b);
    u16 pressed = (u16)((now ^ f->pad_held) & now);
    f->pad_pressed = pressed;
    f->pad_held = now;
    return pressed;
}

/* M_WaitFrames ($5441A): n + 1 frames (dbf), fewer on quit. */
void front_wait_frames_begin(HzGame *g, int n)
{
    g->front_run.frames = (s16)(n + 1);
}

HzRun front_wait_frames_step(HzGame *g)
{
    HzFrontRun *r = &g->front_run;
    if (r->frames <= 0 || g->quit) {
        return HZ_RUN_DONE;
    }
    r->frames--;
    return HZ_RUN_FRAME;
}

/* -- text ------------------------------------------------------------------ */

/* M_SetAttrInline ($56A64): in front, the palette line (the inline word
 * rotated right 3), the plain font. */
void front_text_palette(HzGame *g, int line)
{
    g->front.text_attr = (u16)(0x8000 | ((line & 7) << 13));
}

/* M_SetTileBaseInline ($56AA4): the font set, the palette kept. */
void front_text_font(HzGame *g, u16 base)
{
    g->front.text_attr = (u16)((g->front.text_attr & 0xE000) | base);
}

void front_cursor(HzGame *g, int x, int y)
{
    g->front.cursor_x = (u16)x;
    g->front.cursor_y = (u16)y;
}

/* One character at the cursor's cell of the window, the cursor on: tile
 * = character - $30 + m_text_attr (M_PrintStrAtCursor and the others'
 * loop); (session 92) the font's sheet has a part a tile. */
static void put_char(HzGame *g, u8 c)
{
    HzFront *f = &g->front;
    u16 word = (u16)(c - 0x30 + f->text_attr);
    front_put_part(g, LAYER_W, f->cursor_x, f->cursor_y, word,
                   &g->assets->menu.art_font, word & 0x7FF);
    f->cursor_x++;
}

/* M_PrintStrAtCursor / M_PrintInlineAtCursor. */
void front_print(HzGame *g, const char *text)
{
    for (const char *s = text; *s != '\0'; s++) {
        put_char(g, (u8)(*s == ' ' ? MENU_BLANK : *s));
    }
}

/* M_PrintInlineAt ($56B5A). */
void front_print_at(HzGame *g, int x, int y, const char *text)
{
    front_cursor(g, x, y);
    front_print(g, text);
}

/* Text already in the font's codes (the assets' titles and names). */
void front_print_codes(HzGame *g, const u8 *codes, int n)
{
    for (int i = 0; i < n; i++) {
        put_char(g, codes[i]);
    }
}

/* M_Print2DigitsAtCursor ($56EA6): n, capped at 99, as two digits. */
void front_print_2digits(HzGame *g, int n)
{
    if (n > 99) {
        n = 99;
    }
    u8 digits[2] = { (u8)('0' + n / 10), (u8)('0' + n % 10) };
    front_print_codes(g, digits, 2);
}

void front_box_line(HzGame *g, int x, int y, char left, char fill,
                    char right, int n)
{
    front_cursor(g, x, y);
    put_char(g, (u8)left);
    for (int i = 0; i < n; i++) {
        put_char(g, (u8)fill);
    }
    put_char(g, (u8)right);
}

void front_box(HzGame *g, int x, int y, int w, int h)
{
    front_box_line(g, x, y, BOX_TOP_LEFT, BOX_TOP, BOX_TOP_RIGHT, w);
    for (int r = 1; r <= h; r++) {
        front_box_line(g, x, y + r, BOX_LEFT, MENU_BLANK, BOX_RIGHT, w);
    }
    front_box_line(g, x, y + h + 1, BOX_BOTTOM_LEFT, BOX_BOTTOM,
                   (char)BOX_BOTTOM_RIGHT, w);
}

/* -- palettes ---------------------------------------------------------------- */

/* M_UploadPaletteLines ($56F24): the lines of m_palette whose bits are in
 * mask (b0 line 0 ... b3 line 3) into the palette. */
void front_upload_lines(HzGame *g, unsigned mask)
{
    for (int line = 0; line < 4; line++) {
        if (mask & (1u << line)) {
            video_set_colours(g->video, line * 16,
                              &g->front.palette[line * 16], 16);
            video_shades(g->video, line * 16, &g->front.shade[line * 16],
                         16);
        }
    }
}

/* M_UploadPalette ($56F6E): all of m_palette. (It also clears
 * m_palette_pending, which only code nothing calls sets.) */
void front_upload_palette(HzGame *g)
{
    front_upload_lines(g, 0x0F);
}

/* M_ClearPalette ($56FAA): CRAM and m_palette black. (It also clears
 * m_palette_pending, which only code nothing calls sets.) */
void front_clear_palette(HzGame *g)
{
    front_palette_load(g, 0, NULL, 64);
    front_upload_palette(g);
}

/* (Session 85) front.h. */
void front_palette_load(HzGame *g, int first, const u16 *colours, int n)
{
    HzFront *f = &g->front;
    for (int i = 0; i < n; i++) {
        u16 c = (colours != NULL) ? colours[i] : 0;
        f->palette[(first + i) & 63] = c;
        f->shade[(first + i) & 63] = (colours != NULL)
                                         ? shade_art(&colours[i])
                                         : shade_load(0);
    }
}

void front_target_load(HzGame *g, int first, const u16 *colours, int n)
{
    HzFront *f = &g->front;
    for (int i = 0; i < n; i++) {
        u16 c = (colours != NULL) ? colours[i] : 0;
        f->target[(first + i) & 63] = c;
        f->target_shade[(first + i) & 63] = (colours != NULL)
                                                ? shade_art(&colours[i])
                                                : shade_load(0);
    }
}

void front_palette_glow(HzGame *g, int first, const u16 *colours, int n)
{
    HzFront *f = &g->front;
    for (int i = 0; i < n; i++) {
        f->palette[(first + i) & 63] = colours[i];
        f->shade[(first + i) & 63] = shade_glow(colours[i]);
    }
}

/* M_PaletteSetTarget ($56FE0) */
void front_set_target(HzGame *g)
{
    for (int i = 0; i < 64; i++) {
        g->front.target[i] = g->front.palette[i];
        g->front.target_shade[i] = g->front.shade[i];
    }
}

/* One channel a level ($2 in its nibble) towards the target's. */
static u16 step_channel(u16 now, u16 want, u16 mask, u16 step)
{
    now &= mask;
    want &= mask;
    if (now == want) {
        return now;
    }
    return (u16)(now < want ? now + step : now - step);
}

/* (Session 85) Is `s` the target's shade `t` with a run of steps towards
 * it after (one SHADE_TOWARD step more than `t` has)? */
static bool same_rgb(Rgb8 a, Rgb8 b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

static bool stepped_from(const Shade *s, const Shade *t)
{
    if (s->count != t->count + 1 || s->glow != t->glow || s->art != t->art
        || !same_rgb(s->own, t->own)
        || s->step[t->count].kind != SHADE_TOWARD) {
        return false;
    }
    for (int k = 0; k < t->count; k++) {
        const ShadeStep *a = &s->step[k];
        const ShadeStep *b = &t->step[k];
        if (a->kind != b->kind || a->amount != b->amount
            || a->first != b->first || !same_rgb(a->from, b->from)) {
            return false;
        }
    }
    return true;
}

/* M_PaletteStepToTarget ($57086): every colour's three channels a level
 * towards m_palette_target. */
void front_step_to_target(HzGame *g)
{
    HzFront *f = &g->front;
    for (int i = 0; i < 64; i++) {
        u16 c = f->palette[i];
        u16 t = f->target[i];
        f->palette[i] = (u16)(step_channel(c, t, 0x0E00, 0x200)
                              | step_channel(c, t, 0x00E0, 0x20)
                              | step_channel(c, t, 0x000E, 0x2));
        /* The colour path: the target's shade, stepped from what the
         * entry showed before the first step (a run of steps one step
         * more each time). */
        Shade *s = &f->shade[i];
        const Shade *ts = &f->target_shade[i];
        bool more = stepped_from(s, ts);
        Rgb8 from = more ? s->step[ts->count].from : shade_colour(s);
        if (!more) {
            *s = *ts;
        }
        shade_add(s, SHADE_TOWARD, false, from);
    }
}

/* One nibble of a target colour less `by`, floor 0. */
static u16 darken(u16 nibble, u16 by)
{
    return nibble > by ? (u16)(nibble - by) : 0;
}

/* M_PaletteApplyFade ($570F0): m_palette = the target with
 * m_fade_level / 2 off each channel's nibble. */
void front_apply_fade(HzGame *g)
{
    HzFront *f = &g->front;
    u16 by = (u16)((u16)f->fade_level >> 1);
    for (int i = 0; i < 64; i++) {
        u16 t = f->target[i];
        u16 r = darken(t & 0xF, by);
        u16 gr = darken((t >> 4) & 0xF, by);
        u16 b = darken(t >> 8, by);
        f->palette[i] = (u16)(((b << 8) | (gr << 4) | r) & 0x0EEE);
        f->shade[i] = f->target_shade[i];
        if (by != 0) {
            shade_add_amount(&f->shade[i], SHADE_DARKEN, (u8)by);
        }
    }
}

/* M_FadeToBlack ($56FF6): m_fade_level 0 to $1F, a step a frame, each
 * uploaded after the frame it was made in. M_FadeFromBlack ($57042):
 * m_fade_level $20 down to 0, a step a frame (33 frames), every colour
 * from black up to its target. (Session 80) Each begun, then
 * front_fade_step a frame at a time. */
void front_fade_to_black_begin(HzGame *g)
{
    g->front.fade_level = 0;
    g->front_run.fade_up = false;
    g->front_run.fade_begun = false;
}

void front_fade_from_black_begin(HzGame *g)
{
    g->front.fade_level = 0x20;
    g->front_run.fade_up = true;
    g->front_run.fade_begun = false;
}

HzRun front_fade_step(HzGame *g)
{
    HzFront *f = &g->front;
    HzFrontRun *r = &g->front_run;
    if (r->fade_begun) {
        front_upload_lines(g, 0x0F);
        if (r->fade_up) {
            if (--f->fade_level < 0) {
                return HZ_RUN_DONE;
            }
        } else if (++f->fade_level >= 0x20) {
            return HZ_RUN_DONE;
        }
    }
    r->fade_begun = true;
    front_apply_fade(g);
    return HZ_RUN_FRAME;
}

/* -- sound ------------------------------------------------------------------- */

/* M_Snd_PlaySfxNow ($57328) then M_Snd_FlushSfx ($57342): the effect
 * queued with priority 1, then sent ($02, sfx, 1) and the queue emptied.
 * (The SOUND test's only use; the menus are otherwise silent.) */
void front_play_sfx(HzGame *g, u8 sfx)
{
    g->sfx_priority = 1;
    g->sfx_queued = sfx;
    snd_flush_sfx(g);
}

/* -- MenuModule_Title -------------------------------------------------------- */

/* Menu_TitleFlow ($53028): M_Init, the title; if it ran out (the title
 * song ended before Start) -1, the attract demo; else the options and 0,
 * a game with v_options as they left them. */
void game_begin_title(HzGame *g)
{
    menu_title_flow_begin(g);
    game_run_begin(g, menu_title_flow_step, true);
}

int game_title_result(const HzGame *g)
{
    return g->front_run.flow_result;
}

/* (Session 80) Its phases: the title, the options. */
enum {
    FLOW_TITLE,
    FLOW_OPTIONS
};

void menu_title_flow_begin(HzGame *g)
{
    front_init(g);
    title_run_begin(g);
    g->front_run.flow_phase = FLOW_TITLE;
}

HzRun menu_title_flow_step(HzGame *g)
{
    HzFrontRun *r = &g->front_run;
    if (r->flow_phase == FLOW_TITLE) {
        if (title_run_step(g) == HZ_RUN_FRAME) {
            return HZ_RUN_FRAME;
        }
        if (r->title_result != 0) {
            r->flow_result = -1;
            return HZ_RUN_DONE;
        }
        options_run_begin(g);
        r->flow_phase = FLOW_OPTIONS;
    }
    if (options_run_step(g) == HZ_RUN_FRAME) {
        return HZ_RUN_FRAME;
    }
    r->flow_result = 0;
    return HZ_RUN_DONE;
}
