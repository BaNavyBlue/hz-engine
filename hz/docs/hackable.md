# Hackable, as PS2 is (the plan, 2026-11-25)

The owner, 2026-11-25, on finding the port still drawing through a model
of the VDP: "did you miss the memo that this should follow in the footsteps
of phantasy star 2?", then: "PS2 is almost fully hackable, I think it's
time for you to start focusing on that and not make assumptions about what
counts as recreating sega architecture. Assets are converted into something
hackable like the Mod folder for PS2."

So the rule from here on: **where PS2 has left the hardware's way, this
port leaves it too, without asking whether the hardware detail "changes
what is seen".** Session 25's note ("model hardware only where it changes
what is seen or heard; the VDP model stays as the renderer") is replaced by
this page. Before designing anything here, look at how PS2 does it
(`../phantasy-star-2/ps2`, its `docs/`).

## Where PS2 is

- **Video:** `src/core/video.h`, "a semantic layer, not a VDP emulation.
  There are no VRAM addresses, no control-port write pairs and no DMA
  queue: ported game code says what it wants drawn and the compositor
  works out the pixels." Planes of cells, a sprite list, a scroll per
  layer, palette lines; fades and flashes as calls. Since its build 140
  every frame is composed as colour beside the index plane.
- **Art:** `docs/asset_format.md`, "a file is what you see": a picture is
  a full-colour PNG (RGBA, transparent where nothing is drawn) of exactly
  what the screen shows, with a JSON description a thing (size, anchor,
  frames keyed by the numbers the game uses). Layout A:
  `assets/art/<kind>/<thing>/<thing>.json` and `<frame>.png`; HD pictures
  under the same names in `assets/art_hd/`. No palette, no tile sheet to
  assemble, no VRAM tile numbers. Colour cycles are glow masks
  (`<frame>_slots.png`). Every kind proved equal to the old path on every
  route before its old loader is deleted.
- **Mods:** `docs/mods.md`: any file the game reads, copied to the same
  place under `mods/` and edited; refused mods set aside a file at a time.
  The packaged game writes `mods/originals/`.
- The owner's answers there that carry over here unasked: HD is a bonus
  set laid over the native one, a file at a time, 4x by default; layout A;
  glow masks for colour cycles; no HD stand-ins (the HD check waits for
  painted art); HD drawn without the CRT model, in HDR where there is one.

## Where this port is

Game logic is readable C since session 48 (named fields, no 68k RAM
addresses), and the mods folder is PS2's (session 49). What is still the
hardware's way:

1. **Video is a VDP model** (`src/core/hz_vdp.c`, decided in session 10):
   64 KB of VRAM, CRAM, VSRAM, registers, 68k-style 32-bit VDP commands,
   DMA "by its result", the sprite table walked by link with the 20 a line
   and 320 dots a line limits, raster writes for HBlank. Eight game files
   talk to it as the 68k talked to the chip: `screen.c`, `load.c`,
   `front.c`, `sprites.c`, `game.c`, `game_over.c`, `mapfx.c`, `anim.c`.
2. **The split screen is built from chip tricks**: the window plane over
   plane A plus a fixed H-scroll offset on plane B, the divider as six
   sprites, the HUD strip kept clear of game sprites by cutting sprite 5's
   link until a line-30 HBlank puts it back.
3. **The sprite pipeline is the cartridge's**: a 298-entry list in VDP
   coordinates (screen + $80), a 70-entry window chosen by the multiplexer
   each frame, link bytes, a DMA from the list's 68k address (`0xFF8064`),
   the mech's 16 tiles DMA'd from its ROM address when its frame changes.
4. **The scroll code streams VDP commands** kept in RAM queues
   (`HzScrollQueue`).
5. **The frame model is the 68k's**: code blocks in `game_wait_vblank`,
   which hands the frame over and then runs the VBlank handler;
   `interrupts_on` follows the ported `move #$2700/#$2000,sr`; the display
   off (`$8134`) means no frame passes.
6. **Art is tiles and palettes**: indexed PNGs with palette strips;
   `tiles/*.json` place groups by VRAM tile number (`"first_tile":
   "$240"`); sprite attributes in the code are VRAM words (tile, palette
   line, priority: `$A570`, `$4200`); the HUD frame is nametable words as
   text (`screens/hud_frame.txt`); a team's colour is which palette line a
   sprite is drawn with.
7. **Units' and shots' pictures are found by tile number arithmetic** in
   `sprites.c` and the tables, not by name.

**Step 1 so far (sessions 79-80)** has taken away 1 and 4, and most of 2
and 3: the game draws through the draw layer (`src/core/video.h`), which
keeps its own tiles, cells, colours and sprites; `hz_vdp.c` is a test
tool; no VDP command, DMA, sprite table or raster write is left in the
game. Session 81 took the rest of 2 and 3 (open question 2 answered, the
cap and flicker dropped): the sprite list is in screen pixels, every
sprite is drawn, the multiplexer, its window and the links are gone, and
the divider is the layer's. So step 1 is done.

**Step 2 (sessions 80-81)** has taken away 5: the game runs a frame at a
time (`game_tick`), the title-to-title loop is the game's and tells the
host where its own work goes (`game_begin_main`), and no interrupt
handler, mask or display register is left, only what they come to in a
frame.

## The order

Each step is its own piece of work, proved before the old path goes:
every check's frames (`make check`'s shots, the demos, the title, game
over and the endings, the arena's and replays' games) drawn the new way
equal to the old way pixel for pixel. No step changes what the game does,
so no frame count, replay, network game or AI result moves (and
`NET_GAME_CODE` changes where an asset's format does, since the network
id hashes the assets, and where the display's state a split-screen
network game compares does: step 1, below).

1. **The draw layer.** PS2's `video.c` brought over (planes of cells, the
   sprite list, a scroll a layer, palette lines, the colour plane), with
   what this game needs that PS2's has not: **two views**, each a
   rectangle of the screen with its own camera onto the map and its own
   sprites, and the HUD strip and divider drawn as what they are. The
   eight files say what to draw. The sprite drawers push each sprite into
   the view it is in, in screen pixels; no list in VDP coordinates, no
   window, no links, no DMA. The cartridge's sprite cap and flicker (the
   multiplexer, 20 a line) go: every sprite drawn, no setting (open
   question 2, answered below; every port's rule since 4 December, the
   genesis-port skill).
   The scroll code sets cells; no command queues. Proved against the VDP
   model, then `hz_vdp.c` goes (or stays a test tool, as the 68k
   interpreter does, and nothing in the game links it).
2. **The frame model.** The game steps a frame at a time as PS2's does; no
   blocking wait, no interrupt mask, no VBlank or HBlank handlers, no
   display-off register. The same frames in the same order, so the demos,
   replays and network games are unchanged.
3. **Art as pictures** (PS2's `docs/asset_format.md`, layout A, its
   principles as they stand): `assets/art/<kind>/<thing>/`, RGBA PNGs and
   a JSON description a thing, frames keyed by the numbers the game uses
   (a unit's heading, the mech's frame). Kinds: `units` (each type's
   headings, turrets, its marker), `mech` (jet, robot, shadow, debris),
   `shots`, `hud` (the frame, the bars, the alerts, the font),
   `order_menu` (icons, radar), `title`, `ending`, `screens`. Glow masks for
   the maps' colour cycle and anything else a palette effect touches. The
   maps: their block art as RGBA tile pictures, still edited in Tiled. The
   extractor (`src/extract/`) writes the new files; `make assets_check`
   proves them; the old loader goes kind by kind.
4. **HD**: `assets/art_hd/`, as PS2's, once there is painted art.

## Step 1 as it goes

Step 1 is done in two halves, so the checks against the cartridge keep
proving each move:

- **Half A (session 79): the game calls the draw layer.**
  `src/core/video.h` is the layer's interface, PS2's in shape: tiles by
  number (`video_load_tiles`, `video_clear_tiles`, `video_copy_tile`),
  the cells of three layers by (layer, column, row) (`video_set_tile`,
  `video_set_word`, `video_fill`, `video_fill_rows`), a scroll a layer in
  pixels (`video_scroll`), the colours by index (`video_set_colour(s)`),
  the screen on or off (`video_display`), and the two layouts
  (`video_start_game`, split or wide; `video_start_menus`). The layers:
  B (view B; the menus' picture), A (view A), W (the window: the HUD
  strip, view B's side of a split game, every menu screen in front). The
  game's drawing goes through it: screen.c, load.c, map.c, mapfx.c,
  anim.c, hud.c, order_menu.c, game_over.c, and the menus' front.c,
  title.c, options.c, game_end.c, ending.c. The HUD's bar queue and the
  scroll queues hold a layer and a cell, not a VDP command. Underneath,
  `src/core/video.c` still writes the VDP model, so VRAM is what it was
  and every check against the original still holds. Still on the VDP:
  the sprites (sprites.c's table and DMA, the divider's six in
  screen.c, the loading screen's two in load.c, `front_clear_sprites`),
  the split's raster writes in the HBlank and VBlank handlers (game.c),
  and the state hash's display parts.
- **Half B (session 80): the layer's own store and compositor.**
  `src/core/video.c` keeps the tiles (2,048, by number), the three
  layers' cells, a scroll a layer, the 64 colours and the frame's sprites
  itself, and `video_compose` draws the frame from them, back to front:
  B low, A or W low, sprites low, B high, A or W high, sprites high.
  Nothing in the game holds VRAM, CRAM, VSRAM or a register.
  - **Sprites in screen pixels** (`Sprite`: x, y, tile, size, palette
    line, priority, flips, colour table). `sprites_upload`
    (VDP_UploadSprites) walks the frame's 80 from the RAM list by their
    links, as the chip read them, and pushes each through
    `sprite_from_ram`. The divider's six (screen.c) and the loading
    screen's two (load.c) are pushed as the screen's own, ahead of the
    game's (`video_sprites_game`).
  - **The HUD strip as what it is:** VBlank holds the game's sprites back
    (`video_sprites_hold`), HBlank lets them back from line 32
    (`video_sprites_back`), and the layer draws none of them on the
    strip's lines. No link is cut in a table, no raster write is kept.
  - **The rest:** the mechs' frames are tiles loaded by number
    (`video_load_tiles` at $200 and $210), not a DMA from the ROM. UNITS'
    crowd and the repair truck's colour tables (sessions 61 and 72) are
    the layer's (`video_sprites_behind`, `video_sprite_colours`).
  - **The cartridge's limits, as the layer's rule** until open question 2
    is answered: 80 sprites a frame, 20 and 320 of their pixels a line,
    and the mask (a sprite at x -128 ends its line once another has been
    drawn on it).
  - **`src/core/hz_vdp.c` is `tools/hz_vdp.c`:** only the checks link it.
- **What is left of step 1** (open question 2 answered in session 81: the
  cap and flicker dropped, no setting): the sprite list
  kept in screen pixels and pushed into the view it is in, with no RAM
  list in VDP coordinates, no 70-entry window and no links; the divider
  drawn as a divider, not six sprites in the line counts.
- **The plan for it (session 81)**, the cap and flicker dropped:
  1. *The layer draws every sprite pushed*: no 80 a frame, no 20 or 320
     dots a line, no x -128 mask. Its list grows as it needs.
  2. *The game keeps its frame's sprites in screen pixels* (`Sprite`),
     built by the drawers in the cartridge's order (the mechs' by P2's
     form, as the links ordered them; then every list entry), handed to
     the layer after the frame as now. Sprites_Multiplex, its table, the
     70-entry window, the links and v_sprite5_link go. What is the
     game's own stays: the list's count (past 256 a shot isn't on the
     screen, `SHOT_ON_SCREEN`), UNITS' crowd behind, the HUD strip's hold
     (the layer's), the loading screen's and the radar's sprites where
     the checks compare them with the 68k's RAM.
  3. *The divider as a divider*: the split layout's column at x 144 from
     line 32, in front of the sprites, drawn by the layer from its tiles;
     no sprites 0-5.
  4. *The checks*: the cartridge's side becomes every sprite its game
     asked for (the 68k's RAM: the fixed sprites by their links, then
     the whole list), drawn without the cartridge's limits, against the
     port's. Across builds the netcheck compares the game, the sound,
     the planes and the sprites asked for (a mode both builds get), since
     the screen now differs wherever the cartridge flickered.
  5. `NET_GAME_CODE` 14 (the layer's sprites hash otherwise), so the
     server's AI and the download change together when it goes out.
- **Done (session 81)**, as planned:
  - `video.c`: the frame's sprites on the heap, as many as pushed, each
    drawn on every line it covers (`line_sprites`); `VIDEO_SPRITES`,
    `VIDEO_LINE_SPRITES`, `VIDEO_LINE_DOTS` and the x -128 mask gone. The
    divider is `video_divider` (x 144 from line 32, a 32 x 32 picture of
    tile $500's 4 x 4 on, line 1, in front of every sprite), set by
    Screen_InitGame in a split game; the loading screen and the frames
    push no divider.
  - `sprites.c`: `v_sprite_list` holds `Sprite`s in screen pixels, each
    made by `list_set` / `list_add` from the drawers' cartridge words
    (`sprite_from_ram`: 9 bits less 128); `sprites_multiplex`,
    `sprite_window`, `sprite_mux_phase`, `sprite5_link(_next)` and the
    link bytes gone; the order of the mechs' fixed sprites (6-9) is
    `sprite_order`, walked from the ROM's `SpriteLinksP2Robot/Jet` as the
    links were; `sprites_upload` pushes those four, then every entry, the
    crowd behind. Sprites_InitFixed and `screen_divider` gone (sprites
    0-5 were the divider). `v_sprite_count` and its rules stay (past 256
    a shot is off the screen, past $115 no unit is drawn, and so on).
  - The checks: `hzlayer.sprites(..., listed)` walks the game's table to
    sprite $A, then the whole list as VDP_UploadSprites' DMA found it
    (`hzdemo_check.py`'s VDP reads `v_sprite_list` up to
    `v_sprite_count` as that DMA runs, and forgets it when anything else
    writes the window's place); the port's side counts the divider as
    the cartridge's six (`tools/video_vdp.c`, `drawn_at`).
    `hzview_check.py`'s model draws every sprite (its 20 a line, 320
    dots and its 70-entry error gone). `hz_netcheck --asked` (and
    `hznetcheck.py run --asked`): the state, the layer's tiles, cells,
    colours, scroll and layout, the sprites asked for (the mechs' four,
    the list, the crowd) and the sound, for builds that draw the
    sprites another way.
- **Its proof (session 81):** every check against the cartridge alike
  (the demos, the front, the game's end, the order menu, the HUD, the
  map's animation, the frame loop, the mechs, the combat, the units' moves
  and the repairs, the shots and pans, the units and their AI, the mechs'
  AI, the sound), `rumble`, `replay_check`, `netplay_check` and
  `roundtrip`. The demos' lists are short (31 entries at most; the
  check's side read the 68k's whole list on 14,384 of each 15,416 game
  frames), so `make pans` has a new run a map, the crowd (`CROWD_TOUR`:
  P1 into P2 CPU's base, P2 chasing, both mechs destroyed, the alerts on),
  whose list runs past the 70 entries the cartridge's multiplexer sent a
  frame (71-73, maps 0-2) and past the VDP's 20 sprites a line: every
  sprite is drawn, and every pixel is the view model's, which draws them
  all. `hz_netcheck --asked`, item 5's build (with `--asked`) against
  this one: 32 of 32 seeds the same (29.6 hours of play), so the game,
  the sound, the planes and every sprite the game asked for are what
  they were. The nightmare AI's 256 arena games the same as aa2698c's,
  game for game.

**What the cartridge's VRAM let share** (in half A, tile numbers whose
VRAM the planes or tables also used) and where half B put it:
- the order menu's radar: its 64 tiles (`radar_tile_at`) are cells of
  the layers nothing shows while the menu is open (split view A's in
  layer A's columns 32-63; the others in layer B's rows 24-31 and the
  window's column 48 on). Kept as a QUIRK (`order_menu.c`, `clear_rows`):
  on closing, the cartridge's fill of half a layer's cells also clears
  the radar's tiles there, so for one frame the split view A radar's top
  rows go blank before the second fill clears their cells. The layer
  does the same by asking for it (`video_clear_tiles` on the rows'
  tiles); the first proof run found the frame (seed 1, frame 305);
- the order menu's icons at tiles $6A1-$6B0 (VRAM $D420-$D5FF, beside
  the H scroll table, which uses 4 bytes of it): tiles of their own now;
- Title_Run's clear, $3C0 tiles from $460 (VRAM $8C00 to the end and round
  to $03FF): through the menus' sprite table, scroll table and both layers
  on its way to tiles 0-$1F. Now it clears tiles only; the screen is off,
  and the planes and scroll are set before it comes back on;
- Screen_InitGame's window fill, which in a split game starts in layer
  B's row 23 (where the 68k's VDP address was left) and runs on 1,490
  cells into the window: clear cells either way, so nothing shows it.

**Checks changed:** `tools/hzanim_check.py` leaves register 15 out (the
layer writes no data port, so there is no auto-increment to leave at 2;
register 1, the screen off, is still compared); `tools/hz_hud.c` and
`tools/hz_ordermenu.c` turn a bar's layer and cell back into the 68k's
VDP command for the comparison. **The proof across the change:**
`hz_netcheck --seen` (the game, the screen's pixels and the sound each
frame, not how the screen is held) over 32 seeds of 200,000 frames, the
build before half A and the build after compared.

Half B's checks against the cartridge go through a watcher
(`tools/video_vdp.c`): the layer tells it each change (`video_watch`;
the game never sets one) and it lays them out in a `Vdp` as the
cartridge's VRAM, CRAM, VSRAM and registers, and the tools that compare
memory with the 68k interpreter's read that (hz_demo, hz_front,
hz_gameend, hz_ordermenu, hz_hud, hz_anim, hz_loop, hz_unitmove,
hz_shot). What the layer does not keep, the sprite table, is left out of
the VRAM both sides compare (`tools/hzlayer.py`: a byte the 68k wrote
into the table in use counts as 0), and the demo's, the front's and the
game end's frames compare the sprites as drawn instead: each
shown sprite's place, size, cell word, colour table and first line
(`video_sprites_crc` and `hzlayer.sprites_crc`). `hz_netcheck --frame N
FILE` writes a frame's pixels and colours, to find where two builds'
frames part. **The proof:** the same 32 seeds of 200,000 frames (29.6
hours of play), the half A build and half B's, `--seen`: all 32 the
same.

**The network id:** a split-screen network game exchanges the display's
state (`statehash.c` parts 6-9: VRAM, CRAM, VSRAM, registers). Half A
already changes it: VRAM, CRAM and VSRAM hash as before, and registers
0-18 hold what they did every frame, but the DMA registers (19-23) no
longer hold what the old uploads left (the DMA fill of VDP_Init, the
loading screen's mech frames), until a game's first sprite DMA sets them
alike (seed 1: 258 of its first 3,001 frames differ, all in those five).
Nothing shows them. So `NET_GAME_CODE` is 13 from half A on (a build of
12 refuses one of 13 instead of drifting from it), and the server's AI
and the Windows download change together when step 1 goes out. Half B
changes the display's hash again, under the same 13 (neither half went
out alone): parts 6-9 are now the layer's tiles and cells, its colours,
its scroll, layout and screen on or off, and its sprites (the frame's,
the HUD strip's hold, UNITS' crowd, the colour tables).

Halves A and B went out as aa2698c (session 80); the rest of step 1 waited
on open question 2, answered in session 81, and went in then (above),
under `NET_GAME_CODE` 14.

## Step 2 as it goes

**The shape, PS2's:** `game_tick` runs one frame and returns; the host
shows it, reads the pads and calls it again. A screen is a state with
phases (PS2's `ScreenId`, `TitlePhase`, `FadeState`), not a routine that
loops and waits for the VBlank. Until session 80 the game called the host
instead: every wait was `game_wait_vblank` (or the menus' `front_frame`),
which handed the frame to the host's hook (`g->frame`) and ran the VBlank
handler, so the title flow, the loading screen, a game and its end were
each one long call. Item 4 below turned it round.

**How it goes, so the checks keep proving each move.** A sequence that
runs over several frames becomes a phase machine: a `_begin`, and a
`_step` that goes on from where the last one stopped until it has made a
frame (`HZ_RUN_FRAME`, where the 68k calls VDP_WaitVBlank) or is done
(`HZ_RUN_DONE`). Until the top was done, the old function ran its steps
to the end the 68k's way (`game_run_frames`: a VDP_WaitVBlank for each
frame), so the hosts, the frames and every check against the cartridge
stayed as they were. From the leaves up:

1. the game's own: the map's fade in, the pause, the frame loop's pass
   and Game_Start (session 80);
2. the loading screen and the game over's finale (session 80);
3. the menus: the front's fades, the title, the options, the game's end,
   the endings (session 80);
4. the top: `game_tick`, and main.c, the tools and the server's AI
   turned round to call it, the frame hook gone (session 80); then
   MainLoop_Title's flow in the game, not in each host (session 81);
5. the VBlank and HBlank handlers, the interrupt mask and the display-off
   register made what they come to in a frame: work at its start, the
   HUD strip's hold, a frame not shown (session 81).

**Piece 1 (session 80):** `HzRun` and `game_run_frames` (game.h; gone
with item 4);
Palette_FadeInMap as 12 steps of 4 frames (`palette_fade_in_map_begin`,
`_step`); Game_CheckPause as `game_check_pause_begin` (the demo's Start,
or a pause beginning) and `game_pause_step` (its first frame; Start
held, pressed again, let go; the last VBlank, the frame counter put
back). Their state is in `HzGame` (`fade_in_map_frame`, `pause_phase`,
`pause_saved_frames`), outside the state the hashes cover.

**Pieces 2 and 3 (session 80):** the frame loop's pass
(`game_frame_begin`, `game_frame_step`: its start with the pads and
Game_CheckPause, a pause's frames, the rest up to its VDP_WaitVBlank,
the uploads after it; how it ended in `frame_exit`) and Game_Start
(`game_start_begin` up to the fade, `game_start_step` the fade's frames,
then interrupts on). Game_LoadMap (`game_load_map_begin`,
`game_load_map_step`): its first frame, the tiles, the screen and the
data, the map's tiles, the loading screen's frames, the last frame;
`load_abort` is set only on a frame and stays set, so from the first
test that finds it the rest are skipped. Game_Over up to the game's end
(`game_over_begin`, `game_over_step`, state in `HzGame.over`): the bars'
upload, the units', the blast's two frames, then GameOver_DestroyHQ's
shake, three loops (100, 64, 32 frames) of two frames each (the scroll's
upload, then the sprites'), the last frame; `menu_game_end` and the
display off follow. `nightmare.c`'s look ahead steps its own copy of
the game, so each copy has its own phases.

**Piece 4 (session 80), the menus:** `front_run_frames` runs a menu's
steps as `game_run_frames` does the game's, with M_WaitVBlank's frame
(`front_frame`) for each. M_WaitFrames and the fades
(`front_wait_frames_begin`, `front_fade_to_black_begin`,
`front_fade_from_black_begin`, their `_step`s); M_ClearPlanes as its
frame (none where the display is off: everywhere but the map select)
and `front_clear_planes_after`. Title_Run (`title_run_begin`,
`title_run_step`, PS2's TitlePhase): the SEGA logo's frames and its
fade, the photo's 16 frames and its fade in, 41 frames, the logo's
slide, the copyright line's fade in and its cycle, the song's end, the
fade out. Options_Run (`options_run_begin`, `options_run_step`): a page
in the parts its frames make -- what comes before a frame it starts with,
its drawing up to the first wait for the pads, then a press after each
frame (`page_X`, `X_press`: the next page, or `PAGE_WAIT`); the test
seam `front_probe` before each page, as before. Menu_TitleFlow the
title's steps, then the options'. MenuModule_GameEnd
(`menu_game_end_begin`, `_step`: WINNER and its scroll, the photo's
fade in, the results until a button, the fade out, the endings) and
Ending_Run (`ending_run_begin`, `_step`; a row of scroll
`scroll_row_begin`, `scroll_row_step`). Their state is
`HzGame.front_run` (HzFrontRun), apart from the menus' RAM (HzFront). A
loop a quit ends ends where the 68k's does, and what follows it runs as
before: a wait a quit cuts short makes no frame, and its step goes on in
the same call. (`front_run_frames` and the blocking calls went with item
4.)

**Item 4 (session 80), `game_tick`:** it runs the sequence a host began
(`game_run_begin`: the step, and whether its frames are the menus'
M_WaitVBlank or the game's VDP_WaitVBlank) until it has made a frame to
show, and returns there (`HZ_TICK_FRAME`): at the point VDP_WaitVBlank
called the host's hook, after the HBlank's work and before the frame's
end (`video_frame_done`) and the VBlank handler, which the next tick
runs first. A frame with the display off, or a menu frame after a quit,
is no frame to show (no host saw them before either), and the tick goes
on. What a host runs: `game_begin_title`, `_setup`, `_new` (the
harnesses'), `_start`, `_pass`, `_over` (the finale, MenuModule_GameEnd
and the display off as one sequence, `g->tick_menus` turning over
between them), `_game_end`, `_ending`, and hz_shot's `_frame_end` and
`_wait`. The setup after the title is a sequence too
(`game_setup_begin`, `game_setup_step`: the load's frames, then
.clear_ram). Every host is turned round: main.c (and the headless
build), the server's AI, the checks and tools, and nightmare's look
ahead on its copy. `src/game/tick.h` has their runs of a stage to its
end (`tick_title`, `tick_setup`, `tick_new`, `tick_start`, `tick_pass`,
`tick_over`, `tick_game_end`, `tick_ending`), each with the host's own
frame function; the host's code, compiled into it. The frame hook
(`g->frame`, `g->frame_user`, `HzFrameFn`) is gone, and with it the
blocking calls (menu_title_flow, game_setup_after_title, game_new,
game_start, game_frame, game_over, menu_game_end, ending_preview and
the menus' and the game's inner ones), `game_run_frames`,
`front_run_frames`, `front_frame` and `game_wait_vblank`.

**Item 4's second half (session 81), MainLoop_Title in the game:**
until now each host that runs the whole game (main.c, the netcheck, the
rumble check, the server's AI) chained the stages itself -- the title,
the setup, Game_Start, the passes, Game_Over, the title again -- with
its own work between them. Now the loop is the game's:
`game_begin_main` (game.c, `main_step`) runs it round until a quit (at
the top, after the title or after the setup) or a map past the eight
(`g->setup_result` `HZ_SETUP_NO_MAP`), and the host is told where its
work goes: `game_tick` returns `HZ_TICK_EVENT` (no frame made; a step
returns `HZ_RUN_EVENT`) with `g->event` (an `HzEvent`):

| event | where | what the hosts do there |
|---|---|---|
| `TITLE` | the loop's top, before game_title_prepare | the checks: the title's picks (left alone or played) |
| `SETUP` | the menus over (v_game_type -1: the demo) | the checks: the loading screen's frames from here |
| `GAME` | a game set up, before Game_Start | main.c: a new game's rumble, who plays the CPU, the replay begun; the server's AI: its replay; the checks: their counts, the netcheck's G line |
| `PASS` | a pass of the frame loop over, the next to come | the server's AI thinks (session 64: between frames) |
| `ENDED` | the frame loop over (`g->frame_exit`) | the replay saved, a network game's winner logged; the netcheck's X line |

Flags: `HZ_MAIN_NO_TITLE` (no title the first time round: main.c's
skipped title and the nightmare's game, the checks' first game) and
`HZ_MAIN_ONCE` (round once, then done: a network game, main.c's and the
server's AI's, with no title). tick.h's `tick_main` runs it with the
host's frame and event functions. A host now holds only what is its
own: main.c's outer loop (a network game, or the NIGHTMARE row's, after
the title quits for it) and the network's own set-up and end. Still the
hosts' to chain (they are harnesses, each holding the game at its own
points): hz_arena, hz_demo, hz_replay and the cartridge checks, through
tick.h's runs of a stage.

**Item 5 (session 81), the handlers, the mask and the display off as
what they come to in a frame** (game.c's head, load.c, front.c):

| the 68k's | now |
|---|---|
| VBlank ($4788) | `frame_start`: a game frame's start, the game's sprites held back from the HUD strip if the split runs, the frame counted |
| VBlank_Loading, the L6 stub's target | `load_screen_frame`, the loading screen's step as a frame's start work while `load_screen_on` (`frame_start_work` picks) |
| HBlank ($4760) | `hud_release`: the HUD strip let go from line 32, decided as the frame is shown |
| the interrupt mask (`move #$2700/#$2000,sr`) | `frame_work_on`: false, a frame's start work is held, owed (`frame_start_owed`) and run once when `game_frame_work_on` lets it go (so Game_Start's fade leaves the frame loop's counter at 1) |
| `v_vdp_reg1`'s b6, `m_vdp_reg1`'s b6 | `screen_on`, the game's and the menus': off, a wait for a frame makes none |

`frame_shown` (the frame to the host: none with the screen off; else the
HUD let go if the work is on) and `frame_next` (the next tick's first:
the frame done, then the next one's start work, or owed) are
VDP_WaitVBlank's two halves. What the cartridge's RAM holds and the
checks compare with the 68k's (`v_split_done`, `v_split_enable`,
`v_hud_sprite_cut`, the frame counter) stays as it is, being the game's
own state. Nothing is renamed in the 68k references: a routine's
comment still names VDP_WaitVBlank, VBlank_Loading, IntStubs_Install.

**The proof, step 2 (session 80):** after each piece, the checks against
the cartridge (they compare every frame the game makes, the menus' and
the game's, with the 68k interpreter's) and `hz_netcheck --seen` over
the same 32 seeds of 200,000 frames, step 1's build (aa2698c) and the new
one compared. On the last build, the frame hook gone: every check
against the cartridge alike (the demos, the front, the game's end and
the endings, the order menu, the HUD, the map's animation, the frame
loop, the shots and pans, the units, the mechs and their AI, the sound),
the replays and network play alike, the netcheck 32 of 32 the same,
and the nightmare AI's arena games (against the CPU and the bot, from
either seat, every map and difficulty: 256 games) the same on both
builds, game for game. Nothing a peer exchanges changes, so
`NET_GAME_CODE` stays 13.

**Session 81, item 4's second half:** the netcheck 32 of 32 the same as
aa2698c's (29.6 hours of play: the title, the demos, the loading
screens, the games and their ends, now run by `game_begin_main`); the
full netcheck (the layer's state too) the same as the build before, 6
seeds of 200,000 frames; the rumble check's 16 seeds the same output on
both builds (its games, overs, demos and every shake felt), and `make
rumble`; `replay_check` and `netplay_check` (main.c's local and network
games, the server's AI) alike; `front`, `gameend`, `loop` against the
cartridge.

**Session 81, item 5:** every check against the cartridge alike (the
demos, the front, the game's end, the order menu, the HUD, the map's
animation, the frame loop, the mechs, the combat, the units' moves and
the repairs, the shots and pans, the units and their AI, the mechs' AI,
the sound), `rumble`, `replay_check` and `netplay_check`; the netcheck
32 of 32 the same as aa2698c's (29.6 hours of play); the full netcheck
the same as item 4's build, 6 seeds of 200,000 frames; and the nightmare
AI's arena games (256) the same as aa2698c's, game for game. So step 2
is done: the game runs a frame at a time, and every frame is the one it
made before, in the same order. `NET_GAME_CODE` stays 13 for it.

## Step 3 as it goes

The owner, 2026-12-11, asked to start it: "hackably hell yes".

**Where PS2 is with it** (its docs/asset_format.md, "The order"): the
colour plane (build 140), the colour path (141), the CRT chain on the
colour plane (141a), then the nametable pictures: portraits and cut-scene
pictures, each bound over the cells it was made from, its old loader
deleted once proved (142-156). Its sprites (party, people, monsters),
world maps and windows are not pictures yet. This port's art is mostly
sprites and maps, so here those come sooner, by the same rules: a
picture is a full-colour RGBA PNG of what the screen shows, a JSON
description a thing (layout A, `assets/art/<kind>/<thing>/`), colour
cycles as glow masks, team colours as a team mask (answer 1 below), every
kind proved equal to the old way on every check before its old loader
goes.

**The pieces, in order** (each its own commit, proved before the next):

1. **The colour path** (PS2's 140 and 141 in one): every frame composed
   as colour beside its palette indices, the colours worked out from what
   each palette write means -- the art's own colours as loaded, a colour
   cycle's colour, a fade as colour maths on the art's colour -- and never
   read from the palette. Proved: the colour plane equals the palette
   through the DAC on every frame the checks compose. Nothing changes on
   screen.
2. **The platforms show the colour plane**; the CRT chain on colour
   (PS2's 141a: `crt_down_rgb`, `crt_sharp_rgb`, the beam by value);
   `make crt_check`, `crt_gpu_check`.
3. **The screens' pictures**: the title's photo and logo, the SEGA logo
   and the copyright line (each with its glow mask), WINNER and its photo,
   the endings' pictures, the HUD strip's frame (and, session 88, the
   options screen's radar): `assets/art/screens/`,
   each bound over its cells, its tiles kept as the reference until
   proved, then their loaders out.
4. **Sprites**: a folder a unit type (its headings as frames, its
   turret), the mech (jet, robot, shadow, debris), shots, the HUD's
   sprites and alerts, the order menu's icons and radar; team colours by
   the team mask; the repair truck's colour tables as its masks.
   (Session 89, the first part: the units, the mech, the blasts and the
   jet's shadow; each sprite names its frame, below. Session 90, the second:
   the rest, and every picture drawn with its own shape.)
5. **Maps**: each map's tiles as full-colour tile pictures for Tiled, the
   colour cycle's glow mask, the animated tiles as frames. (Done, session
   91: whole blocks, 32 x 32.)
6. **The fonts**, and the menus' characters. (Done, session 92: with the
   windows' frames, the gauges' bars and the radar's dots.)
7. The extractor writes only the new files; `make roundtrip` packs the
   pictures back through the palette; the old files and loaders gone. (Done,
   sessions 93-96.)
8. HD (`assets/art_hd/`), once there is painted art (PS2's answer 5).

**Piece 1 (session 85), the colour path.** Every palette entry has a
*shade* beside its colour (`Shade`, src/core/video.h): what the game means
by the entry -- the art's own colour as loaded, a colour an effect writes
(a *glow*), or the art's colour under up to three steps of the game's
fades -- and `shade_colour` works out what it shows. `video_compose_colour`
made a frame's colour plane from the shades, never from the palette
(`video_frame_colour` since session 86, the Esc screen's colours with
it).
The steps are the game's palette arithmetic in levels on the DAC ladder
(`cram_level`, `cram_level_value`: a value between two of the ladder's
is a level between theirs, so a painted colour fades as smoothly as a
native one):

| shade step | the game's | what it does to each channel |
|---|---|---|
| `SHADE_DARKEN` *by* | M_PaletteApplyFade (the menus' fades, the copyright's fade in), m_fade_level / 2 | ceil(*by* / 2) levels down, to 0 |
| `SHADE_TOWARD` *n*, from *c* | M_PaletteStepToTarget *n* times (the title's photo from white, WINNER's photo from black) | *n* levels from *c*'s towards the colour, never past it |
| `SHADE_MAP_IN` *n* | Palette_FadeInMap's first *n* steps | from black, a level a step towards the colour + 2 (never past 7; colour 0 only for 2 steps, the rest for 8), then towards the colour |
| `SHADE_MAP_OUT` *n* | Palette_FadeOutStep *n* times (the game's end) | *n* levels down, to 0 |

Who writes what (every palette write now comes with its shade; a write
without one shows in the check): the game's sprite and HUD palettes, line
0 cleared (`video_load_colours`, loads); the map's two cycling colours
(`video_glow`); the map's fade in and the game over's fade out
(`g->map_shade` beside `g->map_palette`, uploaded with it); the menus'
m_palette and m_palette_target (`f->shade`, `f->target_shade`, written
only through `front_palette_load`, `front_target_load`,
`front_palette_glow`, and stepped by `front_set_target`,
`front_step_to_target` and `front_apply_fade` as the palettes are; the
SEGA logo's and the copyright line's cycles are glows). A glow stands in
for the art's colour and the steps after it still work on it: the SEGA
logo's fade out takes its cycling colours for the fade's target
(M_PaletteSetTarget) and darkens them -- the first run of the check found
that, in 19 of the 32 netcheck seeds, where a glow had been shown as it
was. A quirk keeps its
meaning: Start during the copyright's fade in leaves lines 0-2 darkened
in m_palette and the fade to black starts there, so those entries' shades
carry two DARKEN steps.

**The proof**, `HZ_COLOUR_CHECK=1` on any tool that composes frames
(hz_shot, hz_netcheck, the game and hz_headless): every frame, each
pixel's shade colour against its palette colour through the DAC; the
first frame that differs stops the tool with the place, the colour
and the palette's. Nothing changed on screen: the platforms still draw
the palette (piece 2 shows the colour plane). Session 85's runs: the
netcheck's 32 seeds of 200,000 frames (29.6 hours of play: the title,
options, 78 games, 46 game overs and their end screens, 6 attract demos),
every frame as the palette and every seed hashed as before; the title
left alone and both endings, 30,000 frames each; `make shots units pans`,
142,968 frames. (Give the variable to make, `make HZ_COLOUR_CHECK=1 X`:
on Windows an exported one does not reach the recipes.)

**Piece 2 (session 86), the platforms show the colour plane.** The frame
the game hands over is a `PlatformFrame` (src/platform/platform.h): its
colour plane, and beside it the palette path's indices and colours.
`video_frame_colour` makes the colour plane from the colour path: the
game's pixels their entries' shades, the Esc screen's (frame indices
`OVERLAY_BASE` + 0..15, now in video.h) its own colours through the DAC.
The platforms draw the colour plane and no longer work out colours from
the palette:
- the SDL3 platform's SDL_GPU chain and its SDL_Renderer fallback;
- the headless platform's PNGs (`HZ_OUT`, `HZ_FRAMES_DIR`). Its indexed
  PNG (`HZ_OUT_INDEXED`) is still the palette path's indices and PLTE:
  those are the CRT tools' sources.

`HZ_DRAW=palette` draws the palette path instead (`video_frame_palette`),
the platforms saying so on stderr: the reference, as PS2's
`PS2_DRAW=palette`.

The CRT chain takes the colour plane, as PS2's build 141a, brought over
line for line (docs/crt.md, "The frame"):
- the model's source is the colour plane (`crt_source_colour`,
  `crt_value_linear`);
- the beam table has a row for each 8-bit value (`CRT_BEAM_ROWS` 256);
  the ladder's eight values have the rows the eight levels had;
- `crt_gpu_upload` sends the colour plane up as RGBA8, with no palette
  texture;
- two shaders replace two: `crt_down_rgb` and `crt_sharp_rgb` for
  `crt_down` and `crt_sharp`. Their compiled files are PS2's byte for
  byte;
- `crt_ref` and `crt_gpu_check` read the frames' colour planes and have
  PS2's third crop, `every_value`: every 8-bit value in each channel,
  most of them off the ladder.

hz_shot's PNGs are still the palette path's: they are held to the
cartridge's, and the colour check (`HZ_COLOUR_CHECK=1`) holds the two
paths alike.

**The proof**, every result against the tree before (6061287, built from
`git archive` in a scratch folder, the same machine):
- The headless game, every frame's PNG and the last frame's indexed PNG
  byte for byte the same, 27,606 frames in six runs: the title left
  alone; the Esc screen over the SEGA logo and the title, and Start into
  the menus; a split game on map 0 with the mech driven and the Esc
  screen open over it; map 5 wide, left to the CPU; both endings. The
  same again with `HZ_DRAW=palette`.
- `make crt_check` 27 of 27, its report byte for byte.
- `make crt_sim_check` 40 of 40: the title's and the HUD's lines byte for
  byte, and the every-value crop within one code of the model (SDR worst
  1, 27 of 1,992,840 codes; HDR worst 1, 253 of 494,160).
- `./crt_gpu_check` on Direct3D 12 (an RTX 3080 Ti): 105 of 105, the 84
  lines it had before the same to the digit.
- The checks that drive the headless game: `make menu` 51 of 51,
  `mods_check` 20 of 20, `replay_check` (every game as recorded),
  `netplay_check` (all alike) and `q_check` (all agree).
- The window started three ways: the CRT chain on SDL_GPU, `HZ_GPU=0`
  (SDL_Renderer) and `HZ_DRAW=palette`, each saying what it draws.

Not looked at: the picture in the window. The headless frames are the
same bytes; how the window looks at the machine is the owner's to see.

**Piece 3, first part (session 87), the screens' pictures.** The menus'
ten screen pictures are files of their own, `assets/art/screens/<thing>/`
(assets/README.md, "art/"): the title's photo and logo, the SEGA logo and
the copyright line (overseas and Japanese, each with its glow mask),
WINNER's photo, the still life, the grave, the forest and ENDE. The HUD
strip's frame, which is a game screen's, is the second part.

How a picture is drawn (src/core/video.h, PS2's build 142):
- `Picture`: the pixels in full colour (alpha 0 nothing drawn) and its
  glow mask (`slots`: the colour 1-15 a cycle writes at a pixel, or 0).
  `png_load_rgba` (PS2's) reads it, through the mods folder.
- `VideoPicture`, a binding: the picture over a rectangle of a layer's
  cells, with the cell words it was made from (a first word and the rest
  in turn, as `front_picture` lays them, or a table: the copyright's 16
  cells over 24). `front_bind` makes one where the screen draws the
  cells. A binding stands for a cell only while the cell holds its word
  (the priority bit aside) and the cell's tile has not been written since
  the binding (each tile write and binding takes the next `stamp`), so a
  screen that loads other tiles at the same numbers -- the forest over
  the still life, the slide's steps -- draws its tiles until it binds
  again. `shift`: each tile's pixels pushed down so many rows (the title
  logo's slide: its tiles are the logo's rows pushed down 7, 6 ... 0).
- `video_compose_pictures` says what the pictures gave the frame
  (`VideoPictureFrame`: each pixel's binding, colour and mask colour),
  the index still from the tile; `video_frame_colour` shows a picture's
  pixel through its entry's shade (`shade_apply`): the fades and the
  TOWARD steps work on the picture's colours. A glow stands in for it,
  as for a tile.
- **Whose colours** (session 88: now by value, below): a picture is made
  with a palette line of the assets
  (Picture's `palette`: the photo's TankPhotoPalette, the logo's own
  line), and a shade says which assets' colour its entry was loaded from
  (`art`, set by `shade_art` through `front_palette_load` and
  `front_target_load`, and kept through the fades). A picture's pixel
  shows its own colour while its entry holds its palette's colour, and
  the entry's colour otherwise, as its tile would: a line cleared to
  black, or another screen's palette left in it. The first netcheck run
  found that one: WINNER's fade-in clears only line 3's first two
  colours (Winner_FadeIn's QUIRK), and the rest still held MenuPalette's
  black, which the photo showed as its blues at its first frame (seeds
  2, 4, 6 and 7 of 8).

The extractors write the pictures from the same tiles and palettes as
`title/` and `ending/` (tools/hz_extract.py's `write_art`;
src/extract's `ex_write_art`, held to it by `make assets_check`). The
tiles are still loaded and drawn: the palette path stays the reference,
as PS2's did until its build 146a. Their loaders go with piece 7.

**The proof**, the colour check (`HZ_COLOUR_CHECK=1`) now also: a
picture's pixel through its entry's shade equals the palette's colour; a
picture and its tile agree on what is drawn (`stray`); a glow mask names
the tile's colour wherever it has one, and has one wherever a cycle has
lit the tile's entry. Its report counts the pixels the pictures gave.
Every result against the tree before (4b074e4, built from `git archive` in a scratch folder, the same machine):
- `hz_headless`, every frame's PNG hashed: the title left alone 30,000 frames (the headless game has no sound, so the title song never ends and the title stays), `--ending p1` and `--ending p2` 12,000 each -- every frame the same bytes; the colour check on all three, 2,139,227,346, 828,072,000 and 828,534,560 picture pixels, no difference.
- `hz_netcheck`, seeds 1-8 of 200,000 frames (7.4 hours of play: 16 games, 8 game overs and their end screens, an attract demo): 8 of 8 seeds hashed as before; the colour check on every frame, 347,372,179 picture pixels in 5,841 frames (WINNER's photo, the title after the demo).
- `make assets_check`: 172 of 172 files the same, the game id DFAE7776C330B955 as before; `make roundtrip`: 151 regions identical.
- A mod, the title photo with its channels swapped (`mods/art/screens/title_photo/title_photo.png`): the title shows it, the logo and the copyright line as they were; the colour check stops at its first frame, as it should.

Not shown by any run: the Japanese copyright line's picture (the port is always an overseas machine, `hw_version` $A0); it is written, loaded and held by `assets_check`. Not looked at: the window at the machine.

**Piece 3, second part (session 88): the HUD strip's frame and the
radar; and whose colours, by value.** Two more pictures, each bound where
the game draws it:
- `art/screens/hud_frame/`: the HUD strip's frame, 320 x 32, made from
  the HUD's tiles by `screens/hud_frame.txt`'s words (HUDFrameTiles),
  each flipped as its word says, in GamePalettes line 1. Screen_InitGame
  (screen.c) binds it over window rows 0-3 by those words -- a binding
  with a table of words, as the copyright line's. The gauges the HUD
  writes into the strip (hud.c, HUD_FlushBars) put other words in their
  cells, so those cells are drawn from their tiles; the rest of the strip
  is the picture's for the whole game (about 6,800 to 7,700 pixels a
  frame on average in the runs below).
- `art/radar/<n>_<name>/`: each map's radar, 64 x 64, from its
  `radar.png` in the map's palette. MapSelect_Preview (options.c) binds
  it over the preview's 8 x 8 cells at window (26, 3), palette line 3,
  each time the cursor moves to a map. The order menu's radar draws the
  same image in a game, in line 0, from tile numbers that move with the
  view (radar_tile_at): that binding is piece 4's, with the menu's icons.
  No radar uses the colour cycle's colours 2 and $B, so none has a glow
  mask.

The game's palettes (lines 1-3, `video_load_colours` at the load) are
loaded as the art's now (`shade_art`), as the menus' were in the first
part.

**Whose colours, by value.** Session 87 tied a picture to the palette
array its entries were loaded from (a pointer): its pixels showed their
own colours whenever the entry came from that array. A mod of the
palette file fills the same array, so the SEGA logo and the copyright
line kept the picture's colours under a palette mod: `make mods_check`'s
`png` case (`palettes/title.png` inverted) failed from 55d9828 on (the
session did not run it). Now each picture's JSON says which colours it was made
with (`"palette"`, 16 CRAM words as `"$0EEE"`; the loader refuses a
picture without them), and a pixel shows its own colour while its entry
holds the same colour, loaded from the assets (Shade's `art` and `own`),
through the fades; otherwise the entry's, as the tile would -- a line
cleared, another screen's palette left in it (WINNER's photo), or a
palette a mod changed. A mod of a picture shows; a mod of the palette it
was made with recolours the screen as before pictures. `make
mods_check` has two cases more: `art`, the title logo's picture all
magenta (the title differs), and `art_broken`, that picture 8 x 8 (set
aside, the title the same). With stock files nothing on screen
changes: wherever the old test said "its own" the new one does too, and
where only the new one does, the picture's colour and the entry's are
the same colour.

Both extractors write the pictures (`write_art` and `ex_write_art`, which
now take the kind's folder, a cell's flips and the glow mask's colours as
a set, and write the `palette`); `make assets_check` holds the C one to
the Python one, 190 of 190 files. The tiles and `radar.png` are still
loaded and drawn: the palette path stays the reference until piece 7.

**The proof**, every result against the tree before (55d9828, built from
`git archive` in a scratch folder, the same machine):
- `hz_headless`, every frame's PNG hashed, 21,000 frames in three runs:
  the title, Start, the map select stepped through all eight maps and
  back (each radar's preview), ABGRUND on TYPE B, the game driven and the
  Esc screen opened over it, 7,000 frames; a split game on map 0, both
  pads driven, the Esc screen opened and moved in, 6,000; map 5 wide, P1
  the computer, 8,000. Every frame the same bytes. The colour check on
  all three: 73,382,354, 40,042,240 and 54,152,960 picture pixels in
  6,689, 5,878 and 7,998 frames, no difference.
- `hz_netcheck`, seeds 1-8 of 200,000 frames: 8 of 8 seeds hashed as
  55d9828's (7.4 hours of play: 16 games, 8 game overs and their end
  screens, an attract demo), and the colour check on every frame:
  10,800,599,955 picture pixels in 1,575,013 of the 1,600,000 frames, no
  difference.
- `make assets_check`: 190 of 190 files the same (172 and the 18 new),
  the game id DFAE7776C330B955 as before; `make roundtrip`: 151 regions
  identical.
- `make mods_check` 22 of 22 (55d9828 under the same check: 21 of 22, the
  `png` case); `make menu`: all agree; `make replay_check`: all the games
  recorded; `make HZ_COLOUR_CHECK=1 shots units pans` 142,968 frames, every one as the palette's (981,501,952 picture pixels in 142,616 frames: the strip in every game shot), the units and pans checks all ok.
- A mod of `palettes/game.png`, its colours inverted: a game's frame byte
  for byte as 55d9828's (the strip follows the palette, as its tiles
  did).
- A mod, the strip's picture and STRAND's radar with their channels
  swapped: the game's strip and the map select's preview show them, the
  gauges as they were; the colour check stops at the strip's first frame
  (frame 3 of a game started on STRAND), as it should.

Not looked at: the window at the machine.

**Piece 4, first part (session 89): the units and the mech, as frames
the sprites name.** the owner, as it began: "FYI you should be
completely moved away from any hardware emulation in PS2 and PS1". So
a sprite's picture is not bound over tile numbers, which would keep
track of what the tiles hold (the cartridge's VRAM by another name); each
sprite the game hands over says which frame it shows, and is drawn from
that frame. PS2 has not built this part (its docs/asset_format.md, step
3: "a frame a facing and step, whole"; only the plan): this port is the
first.

The files (assets/README.md, "art/"): a picture a frame, a thing's
frames listed in its JSON's `frames` (as PS2's tyler_monitor), the
units' and the mech's each with its team mask:
- `art/units/<type>/`: the six vehicles and the two turrets (headings
  0-4, 24 x 24), the FWA (16 x 16) and INFANTRY (16 x 16: aiming at each
  of 16 headings, the other step of its walk, dying);
- `art/sprites/mech/` (its 64 frames, 32 x 32), `art/sprites/explosion/`
  (a unit destroyed, 6 frames) and `art/sprites/jet_shadow/`.

**Team colours** (The owner's answer 1, below): the frames are made in
P1's palette line (GamePalettes line 2), and each has a team mask, an
indexed PNG like the glow masks: at a pixel the colour (1-15) whose
colour there is the side's, 0 where the picture's own shows. The masks
name the colours lines 2 and 3 differ in (4, 5, 7, 8, $A, $B: the
extractors work them out). A masked pixel shows the entry's colour in
the line the sprite is drawn in -- line 2 for P1, line 3 for P2 -- so a
frame is painted once for both sides, and a mod of a side's line
recolours its units.

**How a sprite names its frame.** `Sprite` (video.h) has `art`, the
frame's picture, and `art_col`, `art_row`, the piece of it in tiles (0, 0
for a whole frame; the debris's 1 x 1 sprites take a tile each of the
mech's frame). The game's state keeps the cartridge's sprite words (the
oracle checks compare them), and those name a frame by its first tile:
UnitDirTable's words, ExplosionFrames, INFANTRY's $400 + 4 x heading, the
shadow's $A570. So `sprite_art` (sprites.c) looks the tile up in a table
the loader makes from the frames (HzAssets' `sprite_art`: each tile of
each frame, its frame and piece), when the sprites are handed over
(sprites_upload; the units behind too). The mechs' tiles ($200, $210)
hold whichever frame each mech shows: their sprites name the mech's
frame in `art_frames` by the mech's `frame` (the loading screen's:
`load_mech_frame`). On the
loading screen the cartridge changes the mechs' look by their tiles alone,
the sprites left as they were; here load_upload_mech hands the two over
again with the new frame. A sprite through a colour table (the repair
truck, its mechanics) has no frame: piece 4's second part.

**Drawing** (video.c, `sprite_art_px`): a sprite with a frame takes each
pixel's colour from it -- flipped as the sprite is -- and its index from
the tile, as a picture over cells: the tiles stay the reference until
piece 7. The colour is the frame's own while its entry holds the colour
the frame was made with there (Picture's `palette`, by value, session
88), the entry's otherwise; at a pixel the team mask names, the entry's
in the line it is drawn in. VideoPictureFrame marks the pixel the
sprite's (`VIDEO_PIC_SPRITE`), and the colour check holds it as the
pictures': through its entry's shade the palette's colour; a stray where
the frame and the tile disagree on drawing, where the team mask names
another colour than the tile's, and where the mask leaves out a pixel
drawn in a side's colour -- one of the colours its thing's masks name,
all its frames' (Picture's `team_colours`, worked out as they load)
(`stray_why` says which). Its report now counts the sprites' pixels.
The first way of that last stray -- the entry's colour not the frame's
where the mask says nothing -- flagged every sprite under a palette mod,
whose colours are rightly the entry's there: the palette mod's run below
found it.

Both extractors write the frames (`write_frames`, `sprite_frame`,
`extract_sprite_art`; `ex_write_frames`, `ex_sprite_art`): 164 frames,
334 files. The tiles are still loaded and drawn from: the palette path
stays the reference until piece 7.

**The proof**, every result against the tree before (1cc27e9, built from
`git archive` in a scratch folder, the same machine), the last build's:
- `hz_netcheck`, seeds 1-8 of 200,000 frames: 8 of 8 seeds hashed as
  1cc27e9's (7.4 hours of play: 16 games, 8 game overs and their end
  screens, an attract demo), and the colour check on every frame:
  12,204,700,667 picture pixels in 1,575,013 of the 1,600,000 frames,
  1,404,100,712 of them sprites', no difference. (The runner says exit
  1 under the colour check: it counts any stderr as a seed failing, and
  the check's report is on stderr; every seed exited 0.)
- `hz_headless`, every frame's PNG hashed, 28,000 frames in four games
  with seeded pads: map 5 wide, P1 the computer, 8,000; a split game on
  map 0, both pads driven, 6,000; map 2, P2 the computer, 6,000; map 7
  wide against the server's AI (`--cpu nightmare`), 8,000. Every frame
  the same bytes, and the colour check on all four: 199,773,798 picture
  pixels in 27,992 frames, 9,785,958 of them sprites', no difference.
- A mod of `palettes/game.png`, its colours inverted (both sides' lines
  with it), in a split game on ABGRUND and a game against the computer
  on STADT, 3,000 frames each: every frame byte for byte as 1cc27e9's
  under the same mod (the units recoloured as their tiles were, P2's
  through the team masks), the colour check clean (5,221,054 sprite
  pixels). The first rule for a side's colour left out stopped it at
  frame 12; the rule by `team_colours` came from it.
- Mods the colour check must stop: the AMR-51D's frames all magenta
  (drawing where the tiles have nothing: "a picture and its tile differ
  on drawing", frame 573, as an AMR-51D comes into view); the mech's team
  masks emptied but one frame's ("a side's colour its team mask leaves
  out", frame 14); all its masks colour 4 ("a team mask names another
  colour", frame 12).
- `make assets_check`: 524 of 524 files the same (190 and the 334 new),
  the game id DFAE7776C330B955 as before; `make roundtrip`: 151 regions
  identical.
- `make mods_check` 25 of 25 (`sprite`, `sprite_broken` and `unit` new:
  docs/mods.md); `make menu`: all agree; `make replay_check`: all the
  games recorded; `make HZ_COLOUR_CHECK=1 shots units pans` 142,968
  frames, every one as the palette's (1,096,493,970 picture pixels in
  142,616 frames, 114,992,018 of them sprites'), the units and pans
  checks all ok.

Not looked at: the window at the machine.

**Piece 4, second part (session 90): the rest of the sprites, the order
menu, and the pictures' own shape.** the owner, told that a picture
still took its outline from the old tile sheet, so that a unit could be
recoloured and not redrawn: "Ok so it's not implemented?" So the shape
came forward from piece 7, straight after the last sprites ("yes go ahead,
start with the shots").

*The pictures* (assets/README.md, "art/"), 120 frames more, 284 in all:
- `art/sprites/`: the shots (`bullet`, `missile`, `shot_burst`), what
  the HUD draws in a view (`out_of_supplies`, `outpost_bar`, `alert`,
  `missile_arrow`), the marks on the order menu's radar (`radar_mech`,
  with a glow mask: the colour cycle blinks them; `radar_post`) and the
  split screen's bar (`divider`);
- `art/units/repair` and `mechanic`: the SUPPLY's and INFANTRY's frames in
  the colours of data/repair.json's tables. A sprite through a colour
  table names its frame there (sprite_art), and is drawn from its tiles
  while the table is off;
- `art/menu/`: the order menu's own unit pictures (`unit_picture`) and the
  orders' icons (`order_icon`).

The order menu's are plane cells, so they are bound over them as the
screens' are (`bind_picture`, order_menu.c), and so is the map's radar
(`radar_bind_page`), two rows of cells at a time as the menu loads it. Which
pages hold the map's image is kept beside the buffer (`radar_map`), not
worked out from the menu's mode: for a refresh after the mode changes, page
0 is still the old mode's (seed 5 of the network check found it, 13,030
frames in).

*The shape.* A picture is now drawn as it is painted: what is drawn, its
colours, and which palette entry each pixel is. Each pixel's entry
(Picture's `entry`) is worked out as the picture loads
(`video_picture_entries`): the one its team mask or glow mask names there,
else the colour of its `palette` it is painted in, by value. PS2 writes a
file of entries beside each frame (its build 199), as its palette lines
give several entries one colour. Here no sprite or menu picture needs
one: outside what the masks name, every colour used is one entry's. ENDE
and the two photos do have entries alike (7 and 12; blacks), and over
cells the tile says which. A colour the palette doesn't have (a mod's)
takes the nearest entry, for the fades, and shows as painted.
- The tiles are still loaded, and are the check's: `art_px` (video.c)
  counts a stray wherever a picture and its tile differ on drawing or,
  new, on the entry, covered pixels too.
- **Mods of the old sheets.** A picture gives way to a mod of the file it
  was made from (`art_yields_all`, assets.c): with a mod of
  `tiles/hud.png`, what it shows is drawn from the tiles, but for a picture
  with a mod of its own. Without this no mod of a tile sheet would show
  any more; since sessions 87 and 89 such a mod had shown its shape in
  the stock picture's colours.
- What a shot hits is not the pictures' business: PIXELS' masks are made
  from the tiles (`tile_rows_build`), which the network game's id covers.
  A redrawn unit is hit where the stock one is. (Until session 93: piece
  7, first part.)
- A sprite's size is still the cartridge's: a unit is 24 x 24.

*`make artcheck`* (tools/hz_artcheck.c, no ROM, 7 s): every frame in every
line and flip the game draws it in, held to its tiles through the game's
own lookup; then painted over in memory -- drawn where the stock frame
isn't, holes in it, a colour no palette has -- and every pixel of the
screen held to the paint. It lists the sprite tiles no picture covers:
$4DB-$4E4 (the blank radar's square), $5AC-$5AE and $5D6-$5FF (the menus'
frame and strip) and $5B0-$5BE (the gauges' bars), pieces of windows for
piece 6. The RP-MC02 icon is drawn from data/repair.json's rows.

**The proof**, every result against the tree before (17d6548, built from
`git archive` in a scratch folder, the same machine), the last build's:
- `hz_netcheck`, seeds 1-8 of 200,000 frames: 8 of 8 seeds hashed as
  17d6548's (7.4 hours of play: 16 games, 8 game overs and their end
  screens, an attract demo), and the colour check on every frame:
  24,346,765,789 picture pixels in 1,575,013 of the 1,600,000 frames,
  11,812,860,552 of them sprites', no difference. (Session 89's count was
  1,404,100,712: the split screen's bar is a sprite, on every line.)
- `hz_headless`, every frame's PNG hashed, 42,400 frames in eight games
  with seeded pads: session 89's four, 28,000, and four of 3,600 that work
  the order menu (both views, both radars, every unit and order, REPAIR,
  TURRETS and PATHS on, UNITS in two). Every frame the same bytes, the
  colour check clean on all eight.
- `make artcheck`: 284 frames in 1,944 drawings, each as its tiles; the
  1,944 painted over, each as painted.
- `palettes/game.png` inverted as a mod, a split game on ABGRUND and one
  against the computer on STADT, 3,000 frames each: every frame byte for
  byte as 17d6548's under the same mod, the colour check clean.
- `make assets_check`: 717 of 717 files the same (524 and the 193 new), the
  game id DFAE7776C330B955 as before; `make roundtrip`: 151 regions
  identical.
- `make mods_check` 30 of 30. By eye: the AMR-51D's headings painted as a
  disc wider than it, in colours no palette has, in a game and in the
  order menu: the disc, with the stock team mask's pixels in the side's
  red; `data/repair.json`'s truck colours changed: the menu's truck in
  them.
- `make HZ_COLOUR_CHECK=1 shots units pans`: 142,968 frames, every one as
  the palette's (1,720,458,983 picture pixels in 142,616 frames,
  738,957,031 of them sprites'), the units and pans checks all ok; `make
  ordermenu` (0 of the 4 seeds' frames differ), `repair` (31 scenes),
  `menu`, `replay_check` and `netplay_check` all agree.

Not looked at: the window at the machine.

**Piece 5 (session 91): the maps.** The map a game is played on is drawn
from pictures: each map's 512 blocks, 32 x 32 pixels each, on one sheet in
full colour (`assets/maps/<n>_<name>/blocks.png`), painted as they show, in
any colours. It is the picture Tiled opens as the map's tileset, which until
now was only a view of the tiles. assets/README.md, "The blocks' pictures",
is the format.

*Where they are.* In the map's own folder, not `assets/art/`: Tiled finds
its tileset beside `layout.tmx`, whose text the network game's id covers, so
the layouts stay as they are and the id with them. HD sheets (piece 8) go
in `assets/art_hd/maps/<n>_<name>/`, by the same names.

*A sheet of whole blocks*, not of 8 x 8 tiles (answer 3: "the block art as
tile pictures"): a block is what a map is laid out in and what a person
paints, and painted whole it need not be made of 512 shared tiles. Each has
- the picture; `blocks_slots.png`, the glow mask of the colour cycles'
  two colours; and `blocks_over.png`, new, where a block is drawn over the
  units (the cartridge's tiles below $40), by the pixel;
- what moves: 4 to 20 pieces of 8 x 8 on the six maps with lava or sea,
  each a list of the pictures in `anim.png` it shows in turn
  (`blocks.json`'s `anim`), and the places in the blocks that show them.
  The cartridge animates by copying tiles over one another, records
  copying what other records have changed (VULKAN's lava). The extractors
  run those copies until they come round -- 4 steps on ABGRUND, 42 on
  VULKAN -- and write what each place shows, so the game's pictures copy
  nothing: a piece is its list and the step the map is at.

*In the draw layer* (video.h): a map cell names the block and the place in
it that it shows (`video_set_block`; `map_cell` finds both, map.c, and an
outpost changing hands gives its new block, mapfx.c). The map's `BlockSheet`
is handed over as its tiles are loaded (`video_blocks`), and steps as they
do (`video_blocks_step`). Any other write of a cell makes it no block's. All
of it is for the drawing alone: in no hash, and outside the id.
- The tiles are still loaded, animated and compared (until piece 7): the
  colour check counts a stray where a block and its tile differ on drawing,
  entry or being over the units, and now says how many pixels were the maps'.
- **Mods.** The sheet gives way to a mod of `tiles.png`, `blocks.txt` or
  `anim.txt`, unless one of its own files is a mod. A mod that paints only
  `blocks.png` need not know what moves: a place painted over stands still.
- **Mended with it:** the game's palette line for the map was not known as
  the assets' (`map_shade` was made with `shade_load`), so the order menu's
  radar, a picture since session 90, showed a mod's paint in the nearest
  of the map's colours in a game. It is `shade_art` now, here and at the
  game's end (`mods_check`'s `radar` case).
- **Speed.** The eight sheets are 16 MB unpacked. The PNG reader's inflate
  decodes by table now (a bit at a time before), and a picture's entry says
  when the pixel is in its palette's own colour (`PICTURE_PLAIN`), which
  nearly all are and need nothing more. The assets load in 0.86 s (0.80
  before this piece), a frame composes in about 1 ms more than the 4.5 it
  took (a check's frame, on a busy PC); the tiles' half of that goes with
  piece 7.

*`make artcheck`* takes the maps in: every block of each map's own, laid out
and drawn by the game's `map_draw_view_wide`, at every step until each piece
has come round twice, held to the tiles as the game's own animation leaves
them; then the sheet, the moving pictures and the over mask painted over,
with sprites under them: every pixel the paint's or the sprite's. Four
faults planted in a scratch copy (a step late, a mirrored piece drawn
straight, the over mask not used, a block's places by column) are each
found.

**The proof**, every result against the tree before (81d76cd, built from
`git archive` in a scratch folder, the same machine):
- `hz_netcheck`, seeds 1-8 of 200,000 frames: 8 of 8 seeds hashed as
  81d76cd's (7.4 hours of play: 16 games, 8 game overs and their end
  screens, an attract demo), and the colour check on every frame:
  88,470,001,302 picture pixels in 1,575,013 of the 1,600,000 frames,
  64,123,235,513 of them the maps', 11,812,860,552 the sprites', no
  difference.
- `hz_headless`, every frame's pixels hashed, 37,000 frames in eight games
  with seeded pads, one a map: every frame the same, the colour check clean
  (1,230,027,452 pixels the maps').
- `make artcheck`: 716 views of the maps' blocks, 216 painted over; the 284
  frames as before.
- `make assets_check`: 750 of 750 files the same (the 33 new and the 8
  `blocks.png`), the game id DFAE7776C330B955 as before; `make
  map_pictures` on a copy writes the same files.
- `make mods_check`: 41 of 41, ten of them new.
- Every map's palette and `palettes/game.png` inverted as mods, the same
  eight games: every frame byte for byte as 81d76cd's
  under them, the colour check clean.
- The shots, units and pans checks under the colour check: 142,968 frames,
  every one as the palette's (9,723,774,400 picture pixels, 8,003,315,417
  of them the maps'), all ok; the order menu (4 seeds, 0 frames differ),
  the game's end (24 runs, all identical), `anim`, `roundtrip` (151 regions
  identical), `repair`, `captures`, `menu`, `replay_check` and
  `netplay_check` all agree.
- The new inflate against the old on 6,000 made-up streams (stored, fixed
  and long codes, cut short, a bit flipped): the same bytes or the same
  refusal for every one.
- By eye: STRAND with its land and sea repainted in colours no palette has,
  in a game: the land as painted, the sea moving, the HQ's lights still
  pulsing.

Not looked at: the window at the machine; the sheets in Tiled itself.

**Piece 6 (session 92): the lettering and the windows.** What is written a
cell at a time from tables of tile numbers is drawn from sheets of parts:
the four fonts (`assets/art/fonts/`), the frame round the order menu's
radar, the gauges' bars, the wide order menu's side panels and the loading
screen's ground (`assets/art/windows/`), the radar of what is near
(`art/radar/blank/`) with a side's unit on it (`art/sprites/radar_dot/`),
and the REPAIR patch's icon. assets/README.md, "The sheets", lists them.
With them everything the game draws is a picture, but for one frame
(below).

*In the draw layer* (video.h): a cell names a part of a sheet, as a map
cell names its block: `video_set_part` (and `video_fill_part`, whole rows)
writes the cell's word with the sheet and the part, and any other write of
the cell makes it no sheet's. It is for the drawing alone: in no hash, and
outside the id.
- **One sheet, several palette lines.** The options' letters are drawn in
  line 0 and line 1, WINNER's in three lines. A sheet is made in one of
  them; a pixel left in its sheet's own colour for its entry shows the
  line's, and one painted otherwise shows its paint in every line: the rule
  the radar's marks have had since session 90.
- **The radar's dots** are plotted in the menu's own tiles by the cartridge.
  Here the radar's page is a picture bound over its cells with a dot of 2 x
  2 pixels a unit on it (`VideoPicture.dot`, `dots`). `HzRadarPage` keeps
  what each page was last loaded with, since for a refresh after the mode
  changes page 0 is still the old mode's, and a menu opened in the other
  mode shows the old pages for some frames. They are in the new mode's
  palette line by then, so the near radar's box shows the map's cycling
  colour 11: the binding says it is drawn in more than one line
  (`VideoPicture.any_line`) and goes by the sheets' rule above, a cycle's
  colour with no glow mask.
- **The Esc screen** (sysmenu.c) drew its letters and frame from the tiles
  itself, over the finished frame. It draws them from the `game` font and
  the HUD strip's picture now, its colours beside its indices
  (`SysMenuFrame`, `video_frame_colour`'s `over`).
- **The tiles left.** The colour check counts the pixels no picture gave
  (`tile_pixels`) and names the first tile and its frame, so piece 7 can
  see that nothing needs the tiles. In 125,000 frames of twelve games there
  is one case, the cartridge's own: as a lost HQ blows up, each new blast's
  record is cleared with no sprite words (FX_SpawnExplosion, $98DA), so for
  its first frame it shows tiles 0-8, the map's first, in the map's
  colours. Kept; piece 7 has to give that frame a picture or leave it out.

*The extractors*: `write_art` takes the parts' names and cell size
(`extract_window_art` and the three fonts' own calls;
`src/extract/ex_sheets.c`). The game's, the options' and the endings' fonts
keep their tiles' order, a character a tile; WINNER's characters, four
tiles each, and the windows' pieces are laid out as they show. `names` in
each JSON says what is where.

*Mods.* A sheet gives way to a mod of the tile sheet it was made from
(`tiles/font.png`, `tiles/hud.png`, `title/menu_font.png`,
`title/winner_font.png`, `ending/story_font.png`), and the REPAIR icon to
one of `data/repair.json`, unless it has its own.

*`make artcheck`* takes the sheets in: every part of each in every line it
is drawn in, on its own screen's layer, held to its tiles and then painted
over; the radar's pages with dots on them, and in the map's line; the
windows as the game's own order menu draws them; the Esc screen. A sprite
tile with no picture is a failure now; there are none.

**The proof**, every result against the tree before (923da58, built in a
worktree in a scratch folder, the same machine):
- `hz_netcheck`, seeds 1-8 of 200,000 frames: hashed as before, the
  colour check clean: 97,304,957,532 picture pixels, 64,123,235,513 of them
  the maps' and 11,812,860,552 the sprites', as in session 91, and
  8,813,793,183 the sheets'; from the tiles 331,672, the blasts of the
  eight HQs lost in seeds 2, 4, 6 and 7.
- `hz_headless`, every frame's pixels hashed, 125,000 frames in twelve
  games with seeded pads (the attract demo, the options, split and wide
  games with the order menu worked from either side, the Esc screen, both
  endings, a game lost, one watched): every frame the same, the colour
  check clean, and no pixel from the tiles but the blasts' (45,852).
- Every palette inverted by mods, the same twelve games: every frame as
  923da58's under the same mods, the colour check clean.
- `make artcheck`: 285 frames, the fonts and windows in 1,970 drawings,
  each as its tiles; the 1,970 painted over, each as painted; the maps'
  views as before.
- `make assets_check`: 772 of 772 files the same (the 22 new and
  `order_icon.json`), the game id DFAE7776C330B955 as before.
- `make mods_check`: 63 of 63, 22 of them new (16 cases, 6 screens).
- The shots, units and pans checks under the colour check: 142,968 frames,
  every one as the palette's (10,222,714,880 picture pixels, 498,940,480 of
  them the sheets'), none from the tiles, all ok.
- The order menu (4 seeds, 1,600 cases, 0 differ), the game's end (24 runs,
  all identical), the front (2 seeds, 300 saved games), `hud`, `loop`,
  `controls`, `anim`, `roundtrip` (151 regions identical), `repair`,
  `captures`, `menu`, `replay_check` and `netplay_check` all agree.
- By eye: the fonts, the frame, the gauges, the side panels and the HUD
  strip repainted in colours no palette has, in the order menu, the wide
  one, the Esc screen, the options and an ending: as painted.

Found by the checks: `hz_netcheck`'s colour check stopped five of the
eight seeds at the near radar's box in the map's line (above; the twelve
games never showed it). It was drawn as the cartridge draws it, but no
picture's rule covered it, and paint on it would have been lost for those
frames; artcheck has the case now, which failed before. `hz_hud` ran the
HUD with no assets at all and fell over at the gauges' sheet; it has an
empty set now, as the other tools do.

Not looked at: the window at the machine.

**Piece 7, first part (session 93): what PIXELS hits is the picture.** The
one thing in the game's rules that was still made from the tile sheets:
where an object is drawn, for the PIXELS patch (docs/pixels.md, "The
pixels"). It is made from the frames now (`HzAssets.art_rows`,
`hz_art_shape`, assets.c), found by the draw layer's own lookup
(`sprite_art`), so a unit redrawn in a mod is hit where it is seen.
- **The network game's id.** The pictures are outside it. A frame that can
  be hit and whose outline isn't its tiles' goes in (`shapes_build`), so
  two players with different outlines never meet in a game they would play
  differently; the stock id and `NET_GAME_CODE` stay. When the tile sheets
  go there is nothing to hold a frame to: hash every frame's shape then,
  with the new code.
- The tiles' own shapes (`tile_rows`, `mech_rows`) stay as what the frames
  are held to, and for a picture that gave way to a mod of its sheet. They
  go with the sheets.

*The proof*, against 4538f1f built in a scratch folder, the same machine:
`make artcheck`, 3,856 shapes, stock and painted over, each where its
picture is drawn; 24 games with PIXELS on, three a map, 846,186 frames, the
same traces; `hz_netcheck` seeds 1-8 of 12,000 frames hashed the same, two
of them with every patch on; `make mods_check` 68 of 68, five of them the
id's; `replay_check` and `netplay_check` all agree; the game id
DFAE7776C330B955; on Linux (gcc 13) no warnings, the same id and artcheck.
With the AMR-51D and the TAX-52 painted as squares a game on ABGRUND goes
another way with PIXELS on and the same way with it off; the build before
plays it the same both times.

**Piece 7, second part (session 94): the cartridge checks compare the
drawn screen.** The checks that run the original's code compared VRAM with
the port's tiles laid out as VRAM (tools/video_vdp.c). Once the tiles go
that says nothing about the art, and the colour check, which holds each
picture to its tile, goes with them. So, while both are still there:
- `tools/hzscreen.py` draws the original's screen from its own video
  memory: both planes, the window, every sprite, the colours through the
  DAC. No sprite limit and no flicker, as the port draws. It stops the
  check on a layout the game doesn't use.
- The port's side is the frame as the window shows it, the colour plane
  of `video_compose_pictures` (`video_vdp_screen`), so what is compared is
  the pictures.
- `make front`, `gameend` and `demo` compare it every frame, `ordermenu` at
  the end of each case; a difference names the pixels and both colours.
- *The order menu's one exception.* The cartridge keeps the radar's tiles
  in cells of the planes nothing shows while a menu is open; the port
  shares no memory. A poked case can show those cells, or a radar they were
  written over, which no game does: pixels that differ there are left out
  and counted (629,563 pixels in 133 of 1,600 cases). The demos compare
  whole screens.

*The proof:* every screen as the cartridge's: the 16 demos and the two
stopped by Start, 63,349 frames; the title and options, 60 runs, 31,589
frames; the game's end, 24 runs, 153,914 frames, 10 runs into the
endings; the order menu, 1,600 cases (8 seeds). And the exception is only
the made-up cases': in 40 games played with random pads, every map in five
modes, 100,000 frames, 72,017 of them with an order menu shown and 1,571
openings, the frame drawn from the pictures was the one the cartridge's
memory makes, to the pixel (a scratch tool, not kept). Nothing under `src/`
changed.

**Piece 7, third part (session 95): the tiles are out of the game.** PS2's
build 214 was the model (`phantasy-star-2/ps2/docs/asset_format.md`, "The
loader out"). The game loads no tile sheet and keeps no tile: everything on
its screen is a picture.
- *The draw layer.* `Video` has no tiles, and none of the loads, clears and
  copies. A cell keeps the cartridge's word, by which a bound picture finds
  its cells; a cell or a sprite that names no picture draws nothing, and
  the colour check counts such pixels ("N undrawn"). What used to end by a
  tile being written again is let go of by name: the split view A's radar
  as `clear_rows` reaches it, the title logo before its slide, an icon of
  an order that has none.
- *The assets.* `tiles/`, the PNGs of `title/` and `ending/`, and each
  map's `tiles.png`, `anim.txt` and `radar.png` are read no more. The six
  palettes some of them gave come from the pictures' own JSON (`art_line`).
  A mod of one of those files changes nothing, and the game says so, with
  where the picture is (`old_sheets_say`; docs/mods.md). `data/
  repair.json` lost the colour tables and the icon the tiles needed, and
  `blocks.txt`'s header says what the file is for now.
- *What the game still read of the tiles.* One thing: the original's CPU
  mechs read past the end of the unit grid, into the order menu's radar
  buffers, and take a byte that isn't 0 for a unit. `radar_byte_drawn`
  (order_menu.c) says which bytes are, from the pages and their dots.
- *The network game's id* is another, and `NET_GAME_CODE` 17: `shapes_build`
  hashes the outline of every frame that can be hit. A replay from before
  plays the same (its hashes leave the display out); `hz_replay` says it is
  another build's, as it does for any.
- *The first frame of a lost HQ's blasts* draws nothing (The owner,
  session 94: "I doubt the missing frame is perceivable by most people"):
  the cartridge shows whatever tile 0 is there. The only frames that differ
  from the build before.
- *The checks* have the tiles instead: `tools/old_tiles.c`, which no part
  of the game links. The old loaders, the cartridge's tile animation (`make
  anim` holds it to the original's code, and `artcheck` the pictures to
  it), and a compositor that draws a frame from tiles alone, to hold the
  game's to. Against the original's code, video memory is compared where it
  holds cells and scroll, by the same rule on both sides (`video_vdp_
  cells`, `hzlayer.py`'s `Cells`); the order menu's radar tiles, which lie
  among the cells, are left out by who wrote them. What the tiles show is
  compared as the drawn screen (the second part).

*The proof*, against 87016c0 built in a scratch folder, the same machine:
- *As the build before*: twelve scripted games (125,000 frames: the
  attract loop, the options, every kind of play, the Esc screen on a
  keyboard and a pad, both endings, a lost HQ, CPU against CPU), a hash of
  each frame as shown; and netcheck's seeds 1 to 8 of 60,000 frames, the
  old tiles left out of its hash. Seeds 1, 3, 4, 5 and 8 hash the same.
  Seeds 2, 6 and 7 lose an HQ: against the old build with the blasts'
  first frames left out, and the screen hashed by its colours, they are the
  same too. By palette entry they aren't: a WINNER letter's pixels that the
  tiles had in colour 2 the picture has in colour 1, and both are black
  (`video_picture_entries` takes the first of two alike). The colour check
  is clean on all of it, nothing undrawn but those blasts (a lost HQ throws
  up a new one every frame, so one of the many on the screen is missing at
  any time).
- *As the cartridge*, video memory and drawn screen: the 16 demos and two
  stopped by Start (63,349 frames), the title and options (60 runs, 29,133
  frames), the game's end (24 runs, 90,024 frames, 5 runs into the
  endings), the order menu (3,200 cases). In the order menu's made-up cases
  a menu poked past its opening is given what the opening does (its radar's
  pages loaded, its plane cleared): 14 of the first 1,600 differed until
  then, all states no game reaches.
- *The other checks:* the map's animation (12,000 passes), the loop, the
  HUD, the units' move and AI (3,200 cases), the CPU mech's AI (87,296
  cases), the mechs, the shots, every map's shots, units and pans; the
  round trip (157 regions, 704,859 bytes), both extractors the same files,
  `artcheck` 3,856 shapes and every drawing, `mods_check` 70 of 70,
  `replay_check`, `netplay_check`. No warnings on Linux. Not run: the
  sound, the CRT and the shaders, which nothing here touches; and the
  window was built and started with no display, its picture not looked at.
- *Older replays:* three games recorded by 87016c0 (NIGHTMARE, ORIGINAL
  with pauses, two players; 39,308 frames) play here with every hash alike.

**Piece 7, fourth part (session 96): the old files are gone.** PS2's build
217 was the model (`phantasy-star-2/ps2/tools/pack_art.py`). This finishes
piece 7, and with it the native art: everything the game draws is a
full-colour picture, and nothing else is kept of it in `assets/`.
- *The extractors* (C and Python) write the pictures alone: 719 files, 48
  fewer. Gone from `assets/`: `tiles/`, `title/`, the PNGs of `ending/`, each
  map's `tiles.png`, `anim.txt` and `radar.png`, and the view
  `screens/hud_frame.png`, whose picture is `art/screens/hud_frame/`. With
  them `make map_pictures` (its sources were those files; `make assets` makes
  the maps' pictures again) and the extraction's last step.
- *`make roundtrip`* packs the pictures back into the cartridge's tiles
  (`tools/pack_art.c`). Each is read with what places it on the screen -- a
  map's block words, the HUD strip's, a sprite's tiles down each column -- so
  each 8 x 8 piece of it is a tile of a block of art and says what that tile
  is; a tile in several pictures has to be the same in all. The maps' moving
  pieces are held to the ROM's animated-tile records, run step by step. Where
  a palette line has a colour twice, a pixel says it is one of the two
  (19,770 pixels, in the photos', ENDE's and WINNER's).
- *What the pictures leave out* is counted, in a table that anything else
  fails: 760 blank tiles, and 367 of the maps' tiles that are drawn on but
  that no block of the map's own places. Those 367 are in no file of
  `assets/` now, only in the disassembly's data; `tools/hzgfx.py` draws them.
- *The checks* read the cartridge's tiles from its image (`tools/old_tiles.c`;
  `hz.md`, or the one `HZ_ROM` names, which `make ROM=` passes on), so
  `artcheck` and `loop` need it assembled.
- *Three texts named old files* in their headers: `screens/hud_frame.txt`
  and `ending/story_p1.txt`, `story_p2.txt`. The network game's id covers
  them, so they waited until it changed for another reason: mended in session
  97, with `NET_GAME_CODE` 18.

*The proof.* The network game's id is what it was, 202F31D68CCEC6D2, and
`NET_GAME_CODE` stays 17: nothing to install on the server. The game's own
code compiled without line numbers is the same in all 62 object files before
and after (under `src/game/` only comments changed), so how it plays and
draws can't have. The tiles read from the image are the ones the sheets gave,
438,891 bytes, compared before the sheets went. Both extractors make the same
files, on Linux the same number and id. The round trip, 144 regions and
696,475 bytes (157 and 704,859 before: the sheets' palettes and the
animation's records have no region of their own now); `artcheck` word for
word as before; `mods_check` 69 of 69; the map's animation, the loop, the
order menu (1,600 cases), the CPU mech's AI (87,296 cases) and `make menu`.
Eighteen faults planted in a copy of `assets/` -- a pixel in each kind of
picture and mask, a piece out of order, a moving place still or mirrored, a
palette's unused colour -- are each caught and named. The Windows icon made
from the mech's picture is `hz.ico` byte for byte. Not run, as the game's
code is the same: the demos, the title, the game's end, netcheck, the shots,
units and pans, the sound, the CRT. The windowed game builds; it wasn't started, nor the
first start's window looked at with its 14 steps.

**Left of step 3:** piece 8, HD, which waits for painted art.

## Answered by the owner (2026-11-26, session 81)

1. **Team colours: one picture and a team mask.** A unit's picture is
   painted once; beside it a mask (as the glow masks for colour cycles)
   says which pixels take the side's colours, red for P1, blue for P2, so
   the sides stay alike. (Not one picture a side.) For step 3.
2. **The cartridge's sprite cap and flicker: dropped.** First "a rule,
   off by default", then, the same day: "We can do away with stock
   flicker behavior we're not making an emulator." So no 70-sprite
   window, no 20 sprites or 320 dots a line, no flicker, and no setting
   for them: every sprite is drawn every frame. Where the checks compare
   with the cartridge, the cartridge's limits are the checks' own (the
   test tools' VDP model), not the game's. For the rest of step 1.
3. **The maps: tile pictures edited in Tiled**, as now but in full
   colour: the block art as tile pictures, so the animated tiles and each
   block's terrain stay as the game uses them. (Not one big picture a
   map.) For step 3.
