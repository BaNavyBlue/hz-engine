# The mods folder (session 49)

Like PS2's (its `docs/mods.md`): a file in `mods/` at the same place as one
in `assets/` is read in place of the game's own, so a player can change the
songs, the pictures or the data and keep the game's files as they are.

## What a player sees

Every start makes the folder if it is missing, writes `mods/README.txt`
(how to use it) if that is missing, and says how many mods are in use and
which they are:

    mods: mods, 1 in use
    mods: mods/sound/songs/03_there_is_no_time_to_lose.txt in place of the game's own

To change a file, copy it from `assets/` to the same place under `mods/`
and edit the copy:

    assets/sound/songs/03_there_is_no_time_to_lose.txt
    -> mods/sound/songs/03_there_is_no_time_to_lose.txt

The game reads the copy at its next start. Deleting the copy undoes it. A
file the game doesn't read is ignored. Any file the game reads can be a
mod: the songs and effects (`sound/`, docs/sound.md), the maps, pictures
and palettes, the JSON data (`assets/README.md` has the formats). A copy of
`sound/sounds.txt` can also name song files of its own, kept in `mods/sound/`:

    song 0 songs/my_title.txt          (mods/sound/sounds.txt)

A song is read from the first there is of: a mod's tracker
(`songs/NN_title.trk`, docs/sound.md, The tracker), a mod's text
(`NN_title.txt`), the game's tracker, the game's text. So a text mod isn't
hidden behind the game's tracker, and a tracker mod is read over both.

(Session 90) A unit, a shot, an icon is redrawn by a copy of its picture:

    assets/art/units/amr_51d/amr_51d_heading_0.png
    -> mods/art/units/amr_51d/amr_51d_heading_0.png

It shows as it is painted, its outline too, in any colours; its size stays
(24 x 24 for a vehicle). With the PIXELS patch on it is hit where it is
painted (session 93), so in a network game both players need a mod that
changes a unit's outline, the same one; other colours alone don't matter. A
frame with a team mask (`..._team.png` beside it) shows the side's colour
wherever the mask names one, whatever is painted there: copy the mask too,
and rub it out where the new frame isn't red or blue. The five headings
are five files. `assets/README.md` ("art/") lists them all.

(Session 95) The older way, a copy of a tile sheet, is gone: the game draws
its pictures alone. A mod of one of these changes nothing, and the game says
so (`mods: ... changes nothing`, with where the picture is now):
`tiles/*.png`, `title/*.png`, `ending/*.png`, and a map's `tiles.png`,
`anim.txt` and `radar.png`. The same goes for `truck_colours`, `mechanic_colours` and the
order's `icon` in a mod of `data/repair.json`, which are passed over in
silence: paint `art/units/repair/`, `art/units/mechanic/` and
`art/menu/order_icon/order_icon_rp_mc02.png`.

(Session 92) So is the lettering, a sheet a font, and the windows' frames:

    assets/art/fonts/game/game.png
    -> mods/art/fonts/game/game.png

That one is the order menu's and this Esc screen's; `menu` is the options',
`winner` the results', `story` the endings'. Keep each letter in its place
on the sheet (`game.json` beside it names them); its shape and colours are
yours.

(Session 91) A map is repainted the same way, by a copy of its block sheet,
the picture Tiled opens:

    assets/maps/3_strand/blocks.png
    -> mods/maps/3_strand/blocks.png

Any colours, 32 x 32 pixels a block. Sea or lava painted over stands still
as painted; to repaint how it moves, copy `anim.png` (its 8 x 8 pictures)
too. What a block does to units stays `blocks.txt`'s, whatever it looks
like, and the outposts and layout stay `layout.tmx`'s. `assets/README.md`
("The blocks' pictures") has the rest: what is drawn over the units, what
glows, which places move.

`--mods DIR` or `HZ_MODS` names another folder; `HZ_MODS=""` turns it off
(the checks do: a tree's own `mods/` never reaches them). The tools
(`hz_sound`, `hz_roundtrip`, the check harnesses) never read it. `mods/` is
in `.gitignore`.

## When a mod is refused

A mod the game refuses is set aside, and the game reads its own file in its
place. It says why, by the mod's own path (and line, for the song text),
and names what it set aside:

    songtext: mods/sound/songs/00_jagd_flieger.txt:33: 'X5': not a note or a command
    mods: mods/sound/songs/00_jagd_flieger.txt set aside: it was refused (above); the game's own assets/sound/songs/00_jagd_flieger.txt is read in its place
    mods: mods, 1 in use
    mods: mods/sound/songs/01_the_previous_war.txt in place of the game's own

The game refuses what its loaders refuse:

- a PNG it can't read;
- JSON that doesn't parse;
- each loader's own checks: a picture of another size, a palette
  short of colours, a map without its layers, a units file without its 14
  records, and so on;
- the song text's refusals: a word it doesn't know, a note out of range,
  an instrument's name it doesn't have or from the other list (an FM
  one on a PSG channel: `docs/instrument_names.md`), a song too long for
  its window, the effects in the song table.

Only the mod the refusal names is set aside; other mods stay. A refusal
that names no mod (the songs together too long for the effects, said
against the game's own `sounds.txt`) sets aside every mod that loader read,
and it runs again. A mod that reads but means something odd (a slower
tempo, a stronger unit) isn't refused: the game plays what it says. So
with a song mod that renames an instrument the Q drum map names
(`q_drums.json`): its entries for the old name are left out, and said
(`docs/instrument_names.md`), until a mod of the map renames them too. Until
now a broken file in `assets/` stopped the game at its start; it still
does, since there is no file of the game's own behind it.

## How it is built

- `src/core/hz_mods.c`: `hz_mods_set(assets, mods)` turns the folder on
  (main.c only). `hz_mods_resolve` gives the path to read for an asset
  path: its mod's, if one is under the folder and not set aside. It notes
  each mod it hands out with the loader step that read it.
  `hz_mods_refused` marks a mod a reader turned down and gives its path for
  the message. `hz_mods_set_aside` sets aside the step's refused mods,
  otherwise every mod the step read.
- Every asset read goes through `hz_file_read`, which resolves.
  `png_load_indexed`, `json_parse_file` and the song text's `src_open`
  resolve first, so that their messages name the mod, and mark it refused
  when they fail. So does `assets.c`'s `fail`.
- `hz_assets_load` runs its loaders as `STEP`s. A step that fails with mods
  set aside runs again; one that fails with none to set aside fails the
  load, as before.
- `main.c`: `--mods`/`HZ_MODS` (default `mods`), then `README.txt`, the
  load, and the report.

## Checked

`make mods_check` (`tools/hzmods_check.py`) runs `hz_headless` with a mod
of each kind, good and broken, each in a scratch mods folder of its own
(four at a time, about a minute and a half). It holds each one to the game with no mods
folder (`HZ_MODS=""`, which also says and writes nothing):

| Case | What the mod is | Expected |
|---|---|---|
| `empty` | an empty folder | 0 in use, README written, the same |
| `song` | the title's first note an octave down | in use; the WAV differs, the frame doesn't |
| `song_broken` | a note `X5` | set aside; the same WAV |
| `song_broken_and_good` | that, and song 1 copied as it is | the broken one set aside, the good one in use |
| `tracker` | the title's tracker with the same note an octave down | in use; the `song` case's WAV |
| `tracker_broken` | a note `X-5` in the title's tracker | set aside; the same WAV |
| `tracker_and_text` | the title's tracker as it is, and the `song` edit | the tracker in use; the same WAV |
| `new_song_file` | `sounds.txt` naming `songs/my_title.txt`, the `song` edit | both in use; the `song` case's WAV |
| `song_too_big` | song 3 grown by 29 KB, and song 1 | both set aside (the refusal names neither) |
| `sounds_broken` | `effects $8010` | set aside |
| `png` | `palettes/title.png` with its colours inverted | in use; the title screen differs (session 88: the copyright line is a picture, made with the colours this replaced, so the inverted ones show, as the tiles would) |
| `png_broken` | `palettes/title.png` not a PNG | set aside; the same |
| `art` | (session 88) the title logo's picture (`art/screens/title_logo/title_logo.png`) all magenta | in use; the title screen differs |
| `art_broken` | that picture 8 x 8 pixels | set aside; the same |
| `sprite` | (session 89) the jet's shadow (`art/sprites/jet_shadow/jet_shadow.png`) all magenta | in use; a CPU game's frame differs |
| `sprite_broken` | that picture 8 x 8 pixels | set aside; the same |
| `unit` | (session 89) the AMR-51D's five headings (`art/units/amr_51d/`) all magenta, their team masks as they were | in use; a CPU game's frame differs (the CPU's guards) |
| `sheet` | (session 90) the shadow's 16 tiles in `tiles/hud.png` a solid square of one colour | (session 95) 0 in use, said to change nothing; the same |
| `sprite_shape` | the shadow's picture a square of that colour | in use; the frame differs |
| `sheet_and_sprite` | that sheet, and the `sprite` case's picture | the picture in use, the sheet said to change nothing; the `sprite` case's frame |
| `old_files`, `old_files_title` | (session 95) all 41 files the game no longer reads, with nothing in them it could | 0 in use, each said to change nothing; a CPU game and the title the same |
| `menu` | (session 90) the order menu's own unit pictures (`art/menu/unit_picture/`) magenta squares, the menu open at the TAX-52 | in use; the frame differs |
| `blocks` | (session 91) every block of ABGRUND (`maps/0_abgrund/blocks.png`) magenta, a colour no palette has | in use; a CPU game's frame shows that magenta |
| `blocks_broken` | that sheet 8 x 8 pixels | set aside; the same |
| `tiles` | one of the map's colours for another in its `tiles.png` | (session 95) said to change nothing; the same |
| `blocks_recoloured` | the same change painted in `blocks.png` and `anim.png` | both in use; the frame differs |
| `radar` | ABGRUND's radar (`art/radar/`) magenta, the order menu open | in use; the frame shows the magenta |
| `sea` | what moves on STRAND (`maps/3_strand/anim.png`) magenta | in use; the frame shows it |
| `sea_still` | STRAND's `blocks.json` with no `anim` | in use; the frame differs |
| `sea_broken` | a piece in it that shows picture 999 | set aside; the same |
| `sea_painted` | STRAND's `blocks.png` magenta, the sea with it | in use; the frame shows it |
| `sea_painted_still` | that, and `blocks.json` with no `anim` | both in use; the `sea_painted` case's frame: painted over, the sea stood still |
| `font`, `font_esc` | (session 92) the game's font (`art/fonts/game/`) magenta, the order menu open; and the Esc screen | in use; the frame shows it |
| `font_broken` | that sheet 8 x 8 pixels | set aside; the same |
| `font_sheet`, `font_sheet_esc` | one colour for another in its tile sheet, `tiles/font.png` | (session 95) said to change nothing; the same |
| `font_recoloured`, `font_recoloured_esc` | the same change painted in the picture | in use; the frame differs |
| `menu_font`, `menu_font_sheet` | the options' font magenta; its tile sheet's white made red | in use, the frame shows it; said to change nothing, the same |
| `story_font` | the endings' font magenta, an ending shown | in use; the frame shows it |
| `frame`, `gauge`, `side_panel`, `loading`, `radar_blank`, `radar_dot` | each of the windows' pictures magenta, where it shows | in use; the frame shows it |
| `id_recoloured`, `id_shadow` | (session 93) an AMR-51D heading's pixels all magenta; the jet's shadow a square | the network game's id stays (`hz_gameid` on a copy of `assets/`) |
| `id_unit`, `id_mech`, `id_missile` | an AMR-51D heading, a mech's frame, a missile's heading drawn as squares | the id changes: PIXELS hits them there |
| `json_broken` | `data/units.json` with a stray `}` | set aside; a CPU game the same |
| `json_refused` | `data/units.json` with no units | set aside; the same |
| `map` | ABGRUND's palette inverted | in use; the game's frame differs |
| `map_broken` | ABGRUND's `layout.tmx` without its layers | set aside; the same |
| `unread` | files the game doesn't read | 0 in use, the same |

70 of 70 agree (68 of 68 before session 95, 63 of 63 before session 93,
41 of 41 before session 92, 30 of 30 before session 91,
25 of 25 before session 90, 22 of 22 before session 89, 20 of 20 before
session 88), the no-mods runs of each screen included. `make roundtrip`, `make sound` and `make menu` hold.
