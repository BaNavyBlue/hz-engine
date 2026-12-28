# hz-engine: working notes

The public version of the herzog-zwei port: the same engine, with no assets
and no ROM data in the tree. A player supplies a cartridge image they own.
The game asks for it on its first start and makes its files from it into
`hz/assets/` itself, in C (`hz/src/extract/`), through the ROM's map
(`hz/hz.sym`, as `hz/src/extract/rom_map.h`). No disassembly is needed or
shipped, and a player needs no Python. README.md is the front page; this
file holds the decisions, what is proved and what is next.

## Decisions (the owner)

* (2026-11-22) Made after ps2-engine, with the same skill: a separate
  repository, so the private tree keeps its assets and history.
* It is the owner's own: github.com/BaNavyBlue/hz-engine, committed as
  BaNavyBlue with the same address as ps2-engine (this clone's git config).
  The private port is written under a pseudonym, and nothing of that alias
  goes into this repository: not in the tools, the docs, the commit
  messages or the history. `tools/sync_private.py` reads the name from the
  private clone's git config, writes it as "the owner", and refuses to
  finish if the name, an address, a machine's IP or a home folder is left.
  The other way holds too: the private tree never names this repository.
* The working copy sits outside the folder that holds the pseudonymous
  repos, so their rules and hooks never apply to it.
* The cartridge: *Herzog Zwei* for the USA, the one image the disassembly
  is of (524,288 bytes, SHA-1 `8f7262102c2b2334f0bc88ee6fd6b08797919176`,
  header `GM MK-1400 -00`). No other is known to the owner.
* No Python extractors: "I don't want python extractors. Minimal library
  acquisition and OS dependent libraries please. ... That means mostly C."
  The private tree's session 78 wrote the extraction in C, linked into the
  game (`hz/src/extract/`, a port of `hz/tools/hz_extract.py`, which stays
  as its reference). It needs no library but the game's own code: the PNG
  reader's inflate (zipped images too), the PNG writer, the LZW and RLE
  unpackers, the song-text builder. The engine's own tools (the sync, the
  release packer, the leak check, the list of proved files) are Python with
  only its own library, for whoever builds the engine, never a player.
* The network game's id hashes a PNG by its picture, not its bytes
  (`NET_GAME_CODE` 12; the owner's choice, "Hash PNGs by picture"), so
  files made by the game's C and the private tree's Pillow play together.
* (2026-11-27) The engine follows the private tree: each of its pushes is
  synced here, proved and released, so the engine's `NET_GAME_CODE` is
  always its builds', and the two play together (and against the same
  AI). The owner: "just keep the engine in sync with stand alone please".
  It had fallen a code behind (12 against 13), and the private builds' AI
  showed as OTHER GAME.
* Licence: MIT for the engine's own work (`LICENSE`, "Copyright (c) 2026
  BaNavyBlue"), including the disassembly's names in `hz/hz.sym`, which are
  the owner's own work. The third parties keep theirs (`NOTICE.md`).
* (2026-11-24) Releases: Windows and Linux; macOS left out for now ("please
  make all releases for repository except mac version for now"). The macOS
  job still builds on pushes to main, not for a tag. The first release is
  `v0.1.0`, as ps2-engine's.
* Working builds come from the repository: GitHub Actions builds Windows,
  Linux and macOS on every push (artifacts), and a `v*` tag publishes them
  as a release. The Windows exe is `make build/dist/HerzogZwei.exe` (no
  console window, stripped, its version from the commit); never `make dist`,
  which packs a tree's assets.

## How the tree is made

```sh
python3 tools/sync_private.py ~/Desktop/GIT/Claude/herzog-zwei    # hz/, scrubbed
(cd hz && make hz_assets && ./hz_assets IMAGE)                    # hz/assets/
python3 tools/assets_list.py --check                              # as proved
(cd hz && make -j4 hz hz_headless)                                # the game
python3 tools/rom_leak_check.py --rom IMAGE --assets PRIVATE/assets \
    --known-text PRIVATE/assets/ending FILES_TO_COMMIT
```

`hz/` is emptied and rewritten by each sync (`hz/.synced-from-private`
marks it), so the engine's own files live outside it, or in `overlay/hz/`
(laid over each sync: the icon and `hz.rc`). The made assets and the builds
go with each sync too: make them again after one. Left behind: the
disassembly (`asm/`, the ROM's bytes written out), `assets/` but for the
port's own five files, every picture and sound (the icon too: the private
tree's is drawn from the game), the private working notes (`HANDOVER.md`,
`unitai_notes.md`, `mine.txt`), the disassembly's naming notes
(`tools/names/`) and its call tree (`tools/hz_tree.html`).

The ROM map is the private tree's `hz.sym`, which `make rom` writes from
the disassembly; `hz/tools/hz_rommap.py` writes `rom_map.h` from it. The
next sync brings both.

Q: the CI pins v1.5.4. A Q checkout of another version may lack
`q/fx/svf.hpp`; pass `Q_DIR=` to a v1.5.4 one.

On the Windows desktop: run MSYS2's Python by its full path from Git Bash.
The sync reads the private clone's `user.name` with the git on the PATH,
and MSYS2's own git does not follow that clone's identity include (Git for
Windows's does). Build in MSYS2's own UCRT64 shell: make run from Git Bash
loses TMP and gcc fails ("Cannot create temporary file in C:\WINDOWS\").

## What is proved

(2026-11-22, on the Windows desktop, from the private tree's commit "The
game makes its own files from the player's cartridge, in C, on its first
start".)

* **The files.** `hz_assets IMAGE` made 144 files in `hz/assets/`; with the
  port's own five, 149 of 149 are the private tree's (`hz/tools/
  hzassets_check.py`: text and JSON byte for byte, PNGs the same picture)
  and give the same network id, `D5A1A52404EC51C1` (`hz/hz_gameid`).
  `tools/assets.sha256` was written from them; the private tree's own
  files, made by Pillow, pass it too (149 of 149), so the PNG digest goes
  by the picture. The private tree's `make assets_check` proves the same
  thing on its side.
* **The sound** is checked as it is made, by the game's own song-text
  builder: the text builds back to the cartridge's 32 KB, and every tracker
  plays as its text (all 144 channels, three turns).
* **The image.** Raw, `.smd`, with a copier's header, zipped (stored and
  deflated): all read. A copy with one byte changed and a short file are
  refused, saying what they are and which image is wanted (no other game's
  image was tried).
* **The build.** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build in
  `hz/` with no warnings (MSYS2 UCRT64). The CI's Windows exe, `make
  build/dist/HerzogZwei.exe Q=1` against Q v1.5.4, built with no warnings,
  6.3 MB, and needs only Windows's own DLLs (`objdump -p`).
* **The package.** `tools/make_release.py --platform windows`, unzipped
  into an empty folder: 305 files, the only ones under `hz/assets/` the
  port's five. Its `HerzogZwei.exe`, started from another folder with a
  zipped image on its command line, made the 149 files in its own folder
  (none where it was started; no `.part` left), passed
  `tools/assets.sha256`, gave the same network id, and went on to the
  title screen. Started again, it went straight to the title.
* **Linux** (2026-11-24, Ubuntu 24.04, gcc 13.3, no SDL3 there): the
  first push did not build on Linux (`png.h` used `size_t` without
  `<stddef.h>`, which MinGW's headers happen to give); fixed in the next
  commit. Then `hz_headless`, `hz_assets` and `hz_gameid` built with no
  warnings, and `make sdl-syntax` passed, which compiles the first-start
  window's Linux branches against SDL's declarations. From the raw image
  and from the zip, the 144 made files were byte for byte the Windows
  build's, and with the port's five the network id was the same. The
  headless game with no files says how to make them.
* **The first release, `v0.1.0`** (2026-11-24, the tag on 78c4b85): GitHub
  Actions built the Windows and Linux packages and published them, the
  owner saw both files on the release. The Actions runs are read by the
  owner (no `gh` on this machine). Before it, up to 2b2f725, the workflow
  file did not parse (a step's name held `: `, copied from the skill's
  example), so Actions ran nothing; fixed with the release commit, along
  with `make_release.py` naming a dotted version's zip wrong (`v0.1.0` as
  `-v0.1.zip`). The owner's own Linux build of 2b2f725 passed too.
* **The leak check** (`tools/rom_leak_check.py` over a copy of the 293
  files to commit, with the private tree's assets, and the ending's and
  menus' texts as known text): 7 files. The port's own five under
  `hz/assets/` (equal to the private tree's, as they should be);
  `hz/src/audio/hz_snd.c`, the Z80 driver's pitch tables (FMFreqTable,
  FMFineTable, PSGPeriodTable, PSGFineTable: about 800 bytes);
  `hz/src/game/tables.c`, the game's small tables (VDP registers, sines,
  directions, the mech's frames, the CPU's launch tables and buy scripts).
  Kept, as ps2-engine keeps its tables. No text quoted. The control, the
  private disassembly's `asm/`: 37 of 37 files flagged.
  `hz/src/game/nm_atlas.c` is not flagged and is not the game's data: the
  nightmare AI's own measurements (its unit AI driven from each block of
  each map, timed to the enemy HQ).
* **Identity.** The sync's checks (no author name or address, no machine
  address, no home folder) and the owner's list of identifying words: only
  this repository's own name is found, in `LICENSE`, `NOTES.md` and
  `hz.rc`.

### The sync of 2026-11-27 (v0.1.1)

From the private tree's commit "Step 1 of the hackable plan: the game draws
through its own draw layer (src/core/video.h), not a VDP model", and the
plan before it (`hz/docs/hackable.md`). The game now draws through a layer
of its own, in place of a VDP model. `NET_GAME_CODE` is 13: no frame changed,
but the display that a split-screen game hashes did.

* **The sync:** 283 files, the author's name put as "the owner" 207 times,
  and nothing left for its checks to refuse.
* **The files:** `hz_assets IMAGE` made 144. With the port's five, 149 of
  149 are as proved (`tools/assets.sha256`, unchanged). The network id is
  `C5F18E693167BD3A`, the same as the private commit's own assets give
  under the same build.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build
  with no warnings (MSYS2 UCRT64, Q v1.5.4). The private commit built on
  Linux (gcc, glibc) with no warnings.
* **The leak check:** 299 files, 8 flagged. Seven are v0.1.0's seven. The
  new one is `hz/tools/video_vdp.c`, a check tool's model of the VDP, with
  the VDP's start-up registers for the game and the menus (38 bytes). They
  are the same values `hz/src/game/tables.c` already carries. Kept, as
  those are.
* **Identity:** as before. Only this repository's own name is found.

### The sync of 2026-11-27 (v0.1.2)

From the private tree's commit "Step 2 of the hackable plan: the frame
model; step 1's rest (every sprite drawn, NET_GAME_CODE 14); the nightmare
AI keeps off a ring of launchers". The game's frame is its own (the title
loop's flow, and the VBlank and HBlank handlers as what they come to in a
frame), the layer draws every sprite and the split's divider, and the
nightmare AI no longer lands to fight under a ring of SAM-42s and GRM-34As
(`hz/docs/nightmare.md`, "The ring round its outpost"). `NET_GAME_CODE` is
14: the display a split-screen network game hashes changed again.

* **The sync:** 284 files, the author's name put as "the owner" 214
  times, and nothing left for its checks to refuse.
* **The files:** `hz_assets IMAGE` made 144. With the port's five, 149 of
  149 are as proved (`tools/assets.sha256`, unchanged). The network id is
  `923A9F53585E4FF3`, the same as the private commit's own assets and the
  server's installed ones give.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build
  with no warnings (MSYS2 UCRT64, Q v1.5.4). The private commit built on
  Linux (gcc, glibc) with no warnings.
* **The leak check:** 300 files, 8 flagged, the same eight as v0.1.1's.
  Kept.
* **Identity:** as before. Only this repository's own name is found.

### The sync of 2026-11-29 (not tagged)

From the private tree's commit "On battery, a frame more in flight
(session 82, with PS2's build 194)", for the owner's Linux laptop, where
the game was "a little choppy" on battery and smooth plugged in. On
battery SDL_GPU lets 3 frames be in flight, 2 plugged in
(`HZ_FRAMES_IN_FLIGHT` fixes it), and `HZ_PACE`'s line ends `in flight N`
(`hz/docs/netplay.md`, "The pace"). Only the window's platform changed, so
`NET_GAME_CODE` stays 14.

* **The sync:** 284 files, the author's name put as "the owner" 214
  times. `hz/hz.sym` shows as changed only by its line endings (the
  private working copy's CRLF); its content is the same.
* **The files:** `hz_assets IMAGE` made 144; 149 of 149 as proved. The
  network id `923A9F53585E4FF3`, the private tree's.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` with no
  warnings. In the private tree: the window here with
  `HZ_FRAMES_IN_FLIGHT=3` and without; on the server (glibc, GCC 13.3)
  `make sdl-syntax` and platform_sdl3.c against SDL3's own headers.
* **The leak check:** the changed files, the same hits as before the sync
  (none).

### The sync of 2026-12-04 (v0.1.3)

From the private tree's commit "PATHS: a unit run into by its own side's
units goes round those standing about (NET_GAME_CODE 15); the nightmare
AI drops by his HQ against a human ...". With the PATHS patch on, a unit
blocked by its own side's units standing about goes round them
(`hz/docs/paths.md`, "Round its own units"); a recording keeps the code
it was made with and plays as it was played. The nightmare AI, against a
human only, carries an attack unit one way and drops it by his HQ, in his
missiles' reach, and leaves a place once a drop there did nothing
(`hz/docs/nightmare.md`, "Drops by his HQ"). `NET_GAME_CODE` is 15.

* **The sync:** 284 files, the author's name put as "the owner" 220
  times, and nothing left for its checks to refuse.
* **The files:** `hz_assets IMAGE` made 144; 149 of 149 as proved. The
  network id is `1356CFE8DFF29024`, the same as the private commit's own
  assets, its Windows download's and the server's installed ones give.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build
  with no warnings (MSYS2 UCRT64, Q v1.5.4). The private commit built on
  Linux (gcc, glibc) with no warnings.
* **The leak check:** the 14 changed files, none with the game's data.
* **Identity:** as before. Only this repository's own name is found.

### The sync of 2026-12-05 (v0.1.4)

From the private tree's commit "CAPTURES: only INFANTRY ordered to an
outpost (AT-101, AT-101H) take one they walk onto, the rest walk through;
a PATCHES row, off by default (NET_GAME_CODE 16) ...". In the original
any INFANTRY that steps onto an outpost's middle is used up raising its
side's hold there, whatever its order (attack HQ, patrol, stand-by); the
new CAPTURES patch, the PATCHES page's twelfth row and off by default,
lets only those ordered to an outpost take one (`hz/docs/captures.md`,
which also sets AT-101 and AT-101H side by side). `make captures` checks
it on every outpost of every map. `NET_GAME_CODE` is 16.

* **The sync:** 286 files, the author's name put as "the owner" 221
  times, and nothing left for its checks to refuse; 10 files changed or
  new.
* **The files:** `hz_assets IMAGE` made 144; 149 of 149 as proved. The
  network id is `DFAE7776C330B955`, the same as the private commit's own
  assets give.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build
  with no warnings (MSYS2 UCRT64, Q v1.5.4). The private commit built on
  Linux (gcc, glibc) with no warnings.
* **The leak check:** the 10 changed files, none with the game's data.
* **Identity:** as before; none of the owner's words in the changed files.

### The sync of 2026-12-12 (not tagged)

From the private tree's commit "Step 3 begun, art as pictures: its plan,
and piece 1, the colour path ...". Step 3 of `hz/docs/hackable.md` makes
the art full-colour pictures, as PS2's are; its first piece gives every
palette entry a shade (`Shade`, `hz/src/core/video.h`): what the game
means by it (the art's colour, a colour cycle's, the fades as colour
maths), from which each frame's colours are made beside the palette's.
`HZ_COLOUR_CHECK=1` proves them equal on every frame a tool composes.
Nothing changes on screen and nothing a network game compares changed, so
`NET_GAME_CODE` stays 16 and no release is cut (as for 2026-11-29's).

* **The sync:** 286 files, the author's name put as "the owner" 222
  times, and nothing left for its checks to refuse; 19 files changed.
* **The files:** `hz_assets IMAGE` made 144; 149 of 149 as proved. The
  network id is `DFAE7776C330B955`, the private commit's and v0.1.4's.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build
  with no warnings (MSYS2 UCRT64, Q v1.5.4).
* **The leak check:** the 19 changed files and the sync's mark, none with
  the game's data.
* **Identity:** as before; none of the owner's words in the changed files.

### The second sync of 2026-12-12 (not tagged)

From the private tree's commit "Step 3's piece 2: the platforms show the
colour plane, and the CRT chain takes it ...". The window and the headless
game now draw each frame's colour plane (`PlatformFrame`,
`hz/src/platform/platform.h`) in place of the palette and its indices;
`HZ_DRAW=palette` draws the old path as the reference. The CRT chain takes
the colour plane as PS2's does: its beam table is by 8-bit value, and
`crt_down_rgb` and `crt_sharp_rgb` replace `crt_down` and `crt_sharp`
(`hz/docs/crt.md`). Every headless frame was proved byte for byte the
same as before, so nothing changes on screen and nothing a network game
compares changed: `NET_GAME_CODE` stays 16 and no release is cut.

* **The sync:** 286 files, the author's name put as "the owner" 223
  times, and nothing left for its checks to refuse; 31 files changed, new
  or gone (the shaders renamed).
* **The files:** `hz_assets IMAGE` made 144; 149 of 149 as proved. The
  network id is `DFAE7776C330B955`, the private commit's and v0.1.4's.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build
  with no warnings (MSYS2 UCRT64, Q v1.5.4).
* **The leak check:** the 23 changed or new files and the sync's mark,
  none with the game's data.
* **Identity:** as before; none of the owner's words in the changed files.

### The third sync of 2026-12-12 (not tagged)

From the private tree's commit "Step 3's piece 3, first part: the menus'
ten screen pictures are files of their own ...". The title's photo and
logo, the SEGA logo, the copyright line (overseas and Japanese, each with
its glow mask), WINNER's photo, the still life, the grave, the forest and
ENDE are now files of their own, `hz/assets/art/screens/<thing>/`
(`hz/assets/README.md`, "art/"): full-colour PNGs the game binds over the
cells they were made from and takes those pixels' colours from
(`Picture`, `VideoPicture`, `hz/src/core/video.h`). `hz_assets` writes
them from the image with the rest. Every headless frame was proved byte
for byte the same as before, and they are read outside the network id:
`NET_GAME_CODE` stays 16 and no release is cut.

* **The sync:** 286 files, the author's name put as "the owner" 223
  times, and nothing left for its checks to refuse; 22 files changed.
* **The files:** `hz_assets IMAGE` made 167, the 23 pictures new; 172 of
  172 the same as the private commit's (PNGs by picture), and
  `tools/assets.sha256` written again from them (172; the old list's 148
  others the same, and `README.md`, the port's own, with its new
  section). The network id is `DFAE7776C330B955`, the private commit's
  and v0.1.4's. The headless game's frame 20,000 (the title) is the
  private build's, byte for byte.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build
  with no warnings (MSYS2 UCRT64, Q v1.5.4).
* **The leak check:** the 22 changed files, the sync's mark and the list:
  only `hz/assets/README.md` lit, as the private tree's own README (kept,
  as before).
* **Identity:** as before; none of the owner's words in the changed files.
* **For the next release:** this is the first sync that adds files the
  game needs. A player who puts the new exe over an old folder keeps the
  old files, which lack the pictures: the game then says it can't load
  its files and to delete `data/units.json` and start again, which makes
  them anew. A fresh folder (the release's zip unpacked) makes them all.
  Say so in the release's notes; a mark that names the files' version
  would make them again by itself.

### The sync of 2026-12-13 (not tagged)

From the private tree's commit "Step 3's piece 3, second part: the HUD
strip's frame and each map's radar are pictures ...". Two more kinds of
picture, `hz/assets/art/screens/hud_frame/` (bound over the strip in
every game, by its cells' words, so the gauges are drawn from their
tiles) and `hz/assets/art/radar/<n>_<name>/` (the map select's preview),
made by `hz_assets` from the image with the rest. And a fix to the third
sync of 2026-12-12: a picture now says in its JSON which 16 colours it
was made with (`"palette"`), and shows its own colours only while its
entry holds those colours, so a mod of a palette recolours a picture's
screen again (from db0dcf8 on, a palette mod no longer changed the title
screen's pictures; never in a release). Every headless frame was proved
byte for byte the same as before in the private tree, and the pictures
are read outside the network id: `NET_GAME_CODE` stays 16 and no release
is cut.

* **The sync:** 286 files, the author's name put as "the owner" 223
  times, and nothing left for its checks to refuse; 18 files changed.
* **The files:** `hz_assets IMAGE` made 185, the 18 pictures' files new
  and the ten pictures' JSONs with their `palette`; 190 of 190 the same
  as the private commit's (PNGs by picture), and `tools/assets.sha256`
  written again from them (190; of the old list's 172, the 161 others
  the same, and the ten JSONs and `README.md`, the port's own, changed).
  The network id is `DFAE7776C330B955`, the private commit's and
  v0.1.4's. The headless game's frame 900 of a game on STRAND (the strip
  through its picture, the colour check on: 6,895,360 picture pixels, no
  difference) and frame 1,030 of the map select (STRAND's radar) are the
  private build's, byte for byte.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build
  with no warnings (MSYS2 UCRT64, Q v1.5.4).
* **The leak check:** the 18 changed files and the list: only
  `hz/assets/README.md` lit, as the private tree's own README (kept, as
  before).
* **Identity:** as before; none of the owner's words in the changed files.
* **For the next release:** as the third sync of 2026-12-12 says, an old
  folder lacks the pictures (18 more files now): the game says to delete
  `data/units.json` and start again. Say so in the release's notes.

### The sync of 2026-12-14 (v0.1.5)

From the private tree's commit "ending.c includes <stddef.h> for its
NULL ...", the one after "Step 3's piece 4, first part: the units, the
mech, the blasts and the jet's shadow are pictures ...". The sprites'
pictures: each unit type's headings, INFANTRY's, the mech's 64 frames,
the blasts and the jet's shadow are a picture a frame
(`hz/assets/art/units/<type>/`, `hz/assets/art/sprites/`), the units' and
the mech's with a team mask (one picture for both sides, the side's
colours where the mask says), made by `hz_assets` from the image with the
rest; each sprite names its frame and is drawn from it. Every headless
frame was proved byte for byte the same as before in the private tree, and
the pictures are read outside the network id: `NET_GAME_CODE` stays 16.

**The Linux build had failed since the sync of 2026-12-12** (a3c1942 on):
`hz/src/game/ending.c` used `NULL` with no header defining it on glibc,
and MinGW's headers define it by other routes, so the Windows builds here
did not show it. The CI's Linux job will have failed on a3c1942, a55126c,
db0dcf8 and 3ffab92 (no release was cut from them). The private commit
includes `<stddef.h>` there; no other file lacks it, and the headless
game, its tools and every other non-SDL C file built with gcc 13 on
Ubuntu with no warnings before this sync.

* **The sync:** 286 files, the author's name put as "the owner" 227
  times, and nothing left for its checks to refuse; 17 files changed.
* **The files:** `hz_assets IMAGE` made 519, the 334 frames' files new;
  of the old list's 190 the 189 others the same, and `README.md`, the
  port's own, changed. `tools/assets.sha256` written again from them
  (524): the private commit's assets are 523 of 524 as it, the README
  differing only by the sync's own change of the author's name. The
  network id is `DFAE7776C330B955`, the private commit's and v0.1.4's.
  The headless game's frame 900 of a game on STRAND (the mechs and the
  units through their frames, the colour check on: 749,050 sprite
  pixels, no difference) is the private build's, byte for byte.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build
  with no warnings (MSYS2 UCRT64, Q v1.5.4).
* **The leak check:** the 17 changed files and the list, none with the
  game's data.
* **Identity:** as before; none of the owner's words in the changed files.
* **The release:** `v0.1.5`, the first since v0.1.4, so it carries the
  four untagged syncs' changes too (the colour path, the colour plane on
  screen, the screens' pictures and these). Its notes (the workflow's)
  now say to unpack an update into a new folder: over an old one the
  game finds files lacking the pictures and says to delete the one it
  names and start again.

### The sync of 2026-12-22 (v0.1.6)

From the private tree's commit "Step 3's piece 4 done: the shots, the marks
and alerts over a view ...". The rest of the sprites and the order menu's
unit pictures, icons and radar are pictures too (`hz/assets/art/sprites/`,
`units/repair/` and `mechanic/`, `menu/`: 284 frames in all), made by
`hz_assets` from the image with the rest; and every picture is drawn with
its own shape, so a mod can redraw a unit and not only recolour it
(`hz/docs/mods.md`). Mods of the old tile sheets show again: a picture
gives way to one. Every headless frame with the game's own files was proved
byte for byte the same as before in the private tree, and the pictures are
read outside the network id: `NET_GAME_CODE` stays 16. (The private commit
built with gcc 13 on Ubuntu with no warnings before this sync.)

* **The sync:** 287 files, the author's name put as "the owner" 228
  times, and nothing left for its checks to refuse; 21 files changed or
  new (`hz/tools/hz_artcheck.c`, `make artcheck`: every picture against
  its tiles).
* **The files:** `hz_assets IMAGE` made 712, the 193 pictures' files new;
  of the old list's 524 the 523 others the same, and `README.md`, the
  port's own, changed. `tools/assets.sha256` written again from them
  (717): the private commit's assets are 716 of 717 as it, the README
  differing only by the sync's own change of the author's name. The
  network id is `DFAE7776C330B955`, the private commit's and v0.1.5's.
  The headless game's frame 900 of a game on STRAND with the order menu
  open (the colour check on: 6,355,242 sprite pixels, no difference) is
  the private build's, byte for byte.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build
  with no warnings (MSYS2 UCRT64, Q v1.5.4).
* **The leak check:** the 21 changed files and the list, none with the
  game's data.
* **Identity:** as before; none of the owner's words in the changed files.
* **The release:** `v0.1.6`. As v0.1.5's, its notes say to unpack an
  update into a new folder: an older version's files lack these pictures.

### The sync of 2026-12-22 (v0.1.7)

From the private tree's commit "Step 3's piece 5: the maps are pictures
...". Each map's `hz/assets/maps/<n>_<name>/blocks.png`, the picture Tiled
opens as its tileset, was a view nothing read; the game draws the map from
it now, whole blocks of 32 x 32 in full colour, with a glow mask, a mask of
what is drawn over the units, and what moves (`anim.png`, `blocks.json`),
all made by `hz_assets` from the image with the rest (`hz/src/extract/
ex_blocks.c`). So a map's ground can be painted over in any colours
(`hz/docs/mods.md`). Every headless frame with the game's own files was
proved the same as before in the private tree, and the pictures are read
outside the network id: `NET_GAME_CODE` stays 16. (The private commit built
with gcc 13 on Ubuntu with no warnings before this sync.)

* **The sync:** 288 files, the author's name put as "the owner" 228
  times, and nothing left for its checks to refuse; 27 files changed or
  new.
* **The files:** `hz_assets IMAGE` made 745, the maps' 33 files new; of
  the old list's 717 the 708 others the same, the eight `blocks.png` now
  the pictures the game draws, and `README.md`, the port's own, changed.
  `tools/assets.sha256` written again from them (750): the private
  commit's assets are 749 of 750 as it, the README differing only by the
  sync's own change of the author's name. The network id is
  `DFAE7776C330B955`, the private commit's and v0.1.6's. The headless
  game's frame 900 of a game on STRAND (the colour check on: 17,883,897
  pixels the map's, no difference) is the private build's, byte for byte.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build
  with no warnings (MSYS2 UCRT64, Q v1.5.4).
* **The leak check:** the 27 changed files and the list, none with the
  game's data.
* **Identity:** as before; none of the owner's words in the changed files.
* **The release:** `v0.1.7`. As v0.1.6's, its notes say to unpack an
  update into a new folder: an older version's files lack these pictures.

### The sync of 2026-12-22 (v0.1.8)

From the private tree's commit "Step 3's piece 7, second part: the checks
that run the cartridge's code compare the drawn screen ...", four commits
on from v0.1.7's:

* **The lettering and the windows are pictures:** the four fonts, the frame
  round the order menu's radar, the gauges' bars, the wide menu's side
  panels, the loading screen's ground, the radar of what is near and its
  dots, the REPAIR patch's icon. `hz_assets` makes them from the image with
  the rest (`hz/src/extract/ex_sheets.c`, new), and each can be painted in
  any colours (`hz/docs/mods.md`).
* **With PIXELS on, what is hit is the picture:** a unit redrawn in a mod is
  hit where it is drawn; two players with different outlines don't meet.
* On battery the window asks for no third frame in flight any more: a frame
  less delay (`hz/docs/netplay.md`, "The pace").
* The checks that run the cartridge's code compare the drawn screen.

With the game's own files it plays and draws as before, but for that delay:
`NET_GAME_CODE` stays 16.

* **The sync:** 290 files, the author's name put as "the owner" 229
  times, and nothing left for its checks to refuse; 48 files changed or
  new.
* **The files:** `hz_assets IMAGE` made 767, 22 of them new; of the old
  list's 750 the 748 others the same, the order icons' list
  (`order_icon.json`) with the REPAIR icon in it, and `README.md`, the
  port's own, changed. `tools/assets.sha256` written again from them (772):
  the private commit's assets are 771 of 772 as it, the README differing
  only by the sync's own change of the author's name. The network id is
  `DFAE7776C330B955`, the private commit's and v0.1.7's. Four headless runs
  (the title, ABGRUND, LOCH, VULKAN against the nightmare AI; 1,500 to
  2,400 frames, the colour check on, no difference and nothing drawn from
  the old tiles) end on the private build's picture, byte for byte.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build
  with no warnings (MSYS2 UCRT64, Q v1.5.4). The private commit's
  `hz_headless`, `hz_assets`, `hz_gameid` and `sdl-syntax` with gcc 13 on
  Ubuntu: none either.
* **The leak check:** the 48 changed files and the list: `hz/tools/
  video_vdp.c` alone, its register values, kept as before.
* **Identity:** as before; none of the owner's words in the changed files.
* **The release:** `v0.1.8`. As v0.1.7's, its notes say to unpack an
  update into a new folder: an older version's files lack these pictures.

### The sync of 2026-12-23 (v0.1.9)

From the private tree's commit "The package takes assets/ again ...", two
commits on from v0.1.8's; the work is the first's, "Step 3's piece 7, third
part: the tiles are out of the game ...":

* **The old tile sheets are out of the game:** everything it draws is a
  picture (`assets/art/`, each map's `blocks.png` and `anim.png`). A mod of
  an old sheet (`tiles/`, `title/`, `ending/`'s PNGs, a map's `tiles.png`,
  `anim.txt`, `radar.png`) changes nothing now, and the game says so with
  where its picture is (`hz/docs/mods.md`). `hz_assets` still makes the old
  sheets, for the checks alone.
* The first frame of each blast of a lost HQ is left out (the cartridge
  shows whatever tile 0 is there); every other frame is as before.
* **`NET_GAME_CODE` 17, and another network id:** it plays only with its
  own kind, and meets the server's AI once the server has the AI built from
  the same private commit.

* **The sync:** 292 files, the author's name put as "the owner" 228 times,
  and nothing left for its checks to refuse; 56 files changed or new under
  `hz/`.
* **The files:** `hz_assets IMAGE` made 767, as many as before; 11 of them
  differ from v0.1.8's, all text (each map's `blocks.txt`, three pictures'
  JSON), and of the port's own five `data/repair.json` and `README.md`.
  `tools/assets.sha256` written again from them (772): the private commit's
  assets are 772 of 772 as it. The network id is `202F31D68CCEC6D2`, the
  private commit's. Four headless runs (the title, ABGRUND, LOCH, VULKAN
  against the nightmare AI; 1,500 to 2,400 frames, the colour check on, no
  difference and no pixel undrawn) end on the private build's picture, byte
  for byte.
* **Over an older version's folder:** with the files v0.1.8 made it loads
  and plays, but its network id is another (`0DD546E2A7D7FE06`), so it would
  meet nobody. With `assets/data/units.json` deleted, `hz` made the files
  anew over them from the image on its command line, and the id is right.
  The release's notes say so now; they said only that it can't load them.
* **The build:** `hz`, `hz_headless`, `hz_assets` and `hz_gameid` build with
  no warnings (MSYS2 UCRT64, Q v1.5.4); this tree's `hz_headless`,
  `hz_assets`, `hz_gameid` and `sdl-syntax` with gcc on Ubuntu: none either.
* **The leak check:** the changed files and the list: `hz/tools/
  video_vdp.c`'s register values, kept as before, and the port's own
  `README.md` and `data/repair.json`, the same as the private tree's, as
  they should be.
* **Identity:** as before; none of the owner's words in the changed files.
* **The release:** `v0.1.9`.

### The sync of 2026-12-24 (v0.1.10)

From the private tree's commit "Step 3's piece 7 finished: the old tile
sheets are gone from assets/ and from both extractors ...", the one after
v0.1.9's:

* **`hz_assets` makes no old tile sheet any more:** 719 files in 14 steps,
  not 767 in 15. `tiles/`, `title/`, `ending/`'s PNGs, each map's
  `tiles.png`, `anim.txt` and `radar.png` and `screens/hud_frame.png` are
  gone, so `assets/` holds one picture of each thing to paint. The game had
  stopped reading them in v0.1.9.
* The checks read the cartridge's tiles from its image
  (`hz/tools/old_tiles.c`), and the round trip packs the pictures back into
  the cartridge's bytes (`hz/tools/pack_art.c`, new).
* The game plays and draws as v0.1.9: under `hz/src/game/` only comments
  changed. `NET_GAME_CODE` stays 17 and the network id is the same, so the
  two versions play together, and with the server's AI.

* **The sync:** 293 files, the author's name put as "the owner" 228 times,
  and nothing left for its checks to refuse; 33 files changed or new under
  `hz/`, one gone (`ex_views.c`).
* **The files:** `hz_assets IMAGE` made 719; with the port's own five, 724.
  Of the 772 before, 48 are gone and 9 differ, all text (each map's
  `blocks.json`, which names where it was made from, and `README.md`).
  `tools/assets.sha256` written again from them: the private commit's assets
  are 724 of 724 as it. The network id is `202F31D68CCEC6D2`, the private
  commit's and v0.1.9's. Four headless runs (the title, ABGRUND, LOCH,
  VULKAN against the nightmare AI; 1,500 to 2,400 frames, the colour check
  on, no difference and no pixel undrawn) end on the private build's
  picture, byte for byte.
* **Over an older version's folder:** with the files v0.1.9 made it plays
  (ABGRUND, 600 frames) and its network id is right; the 48 old files stay
  there, unused. Over v0.1.8's or older, as the v0.1.9 sync says. The
  release's notes say so.
* **The build:** `hz`, `hz_headless`, `hz_assets`, `hz_gameid` and the
  release's `HerzogZwei.exe` build with no warnings (MSYS2 UCRT64, Q
  v1.5.4), the exe needing only Windows's own DLLs. The private commit's
  `hz_headless`, `hz_assets`, `hz_gameid` and `sdl-syntax` with gcc on
  Ubuntu: none either.
* **The package:** unzipped into an empty folder and started from another
  one with a zipped image on its command line, it made the 719 files in its
  own folder (724 of 724 as proved, no `.part` left) and went on; started
  again, it didn't make them again. SDL's dummy display, so no window was
  looked at.
* **The leak check:** the 33 changed files: only the port's own
  `README.md`, the same as the private tree's, as it should be.
* **Identity:** as before; none of the owner's words in the changed files.
* **The release:** `v0.1.10`.

### The sync of 2026-12-25 (v0.1.11)

From the private tree's commit "A SUPPLY works loose, and the nightmare AI
keeps its launchers filled ...", the one after v0.1.10's:

* **With the SUPPLY patch, a SUPPLY that is hemmed in works loose:** it
  serves what is in its reach, and leaves a customer it doesn't get to in
  15 s alone for 30 s. A recording of an earlier version plays as it was
  played.
* **The nightmare AI** keeps its launchers filled, puts no attack unit down
  where no way leads to the enemy HQ, and takes the outposts near its own
  bases first (`hz/docs/nightmare.md`).
* **`NET_GAME_CODE` 18, and another network id:** it plays only with its
  own kind, and meets the server's AI once the server has the AI built from
  the same private commit.

* **The sync:** 293 files, the author's name put as "the owner" 242 times,
  and nothing left for its checks to refuse; 16 files changed under `hz/`.
* **The files:** `hz_assets IMAGE` made 719; with the port's own five, 724.
  Four differ from v0.1.10's, all text: the two endings' stories and
  `screens/hud_frame.txt`, whose headers named old files, and `README.md`.
  `tools/assets.sha256` written again from them: the private commit's assets
  are 724 of 724 as it. The network id is `CBD88A3AD14BDBDD`, the private
  commit's. Four headless runs (the title, ABGRUND, LOCH, VULKAN against the
  nightmare AI; 1,500 to 2,400 frames, the colour check on, no difference
  and no pixel undrawn) end on the private build's picture, byte for byte.
* **Over an older version's folder:** with the files v0.1.10 made it plays,
  but its network id is another (`BF57A8765EC35F53`: the network id covers
  the three texts' headers), so it would meet nobody. With
  `assets/data/units.json` deleted, the packaged game made the files anew
  over them, and the id is right. The release's notes say so now; they said
  an update over v0.1.9's works as it is.
* **The build:** `hz`, `hz_headless`, `hz_assets`, `hz_gameid` and the
  release's `HerzogZwei.exe` build with no warnings (MSYS2 UCRT64, Q
  v1.5.4), the exe needing only Windows's own DLLs. This tree's
  `hz_headless`, `hz_assets`, `hz_gameid`, `hz_server` and `sdl-syntax` with
  gcc on Ubuntu: none either.
* **The package:** unzipped into an empty folder and started from another
  one with a zipped image on its command line, it made the 719 files in its
  own folder (724 of 724 as proved, no `.part` left) and went on; started
  again, it didn't make them again. SDL's dummy display, so no window was
  looked at.
* **The leak check:** the changed files: only the port's own `README.md`,
  the same as the private tree's, as it should be.
* **Identity:** as before; none of the owner's words in the changed files.
* **The release:** `v0.1.11`.

### The sync of 2026-12-26 (v0.1.12)

From the private tree's commit "The nightmare AI forgets its drive tests at
a game's start ...", the one after v0.1.11's:

* **The nightmare AI** forgets its drive tests at a game's start, so a game
  in `hz_arena` no longer hangs on the games before it in the same run. No
  rule of play changed.
* **`NET_GAME_CODE` 18 and the same network id** (`CBD88A3AD14BDBDD`): it
  plays with v0.1.11 and with the server's AI as it is.

* **The sync:** 293 files, the author's name put as "the owner" 242 times;
  two files changed under `hz/`: `src/game/nightmare.c`, `docs/nightmare.md`.
* **The files:** `hz_assets IMAGE` made 719; with the port's own five, 724
  of 724 as proved (`tools/assets.sha256` unchanged). Four headless runs
  (the title, ABGRUND, LOCH, VULKAN against the nightmare AI; 1,500 to
  2,400 frames, the colour check on, no pixel undrawn) end on the private
  build's picture, byte for byte.
* **The build:** `hz`, `hz_headless`, `hz_assets`, `hz_gameid` and the
  release's `HerzogZwei.exe` with no warnings (MSYS2 UCRT64, Q v1.5.4);
  `hz_headless`, `hz_assets`, `hz_gameid`, `hz_server` and `sdl-syntax` with
  gcc on Ubuntu: none either.
* **The package:** unzipped into an empty folder and started from another
  one with a zipped image on its command line, it made the files in its own
  folder (724, the proved ones, no `.part` left) and went on; started again,
  it didn't make them again. SDL's dummy display, so no window was looked at.
* **The leak check** and the owner's words: nothing in the changed files.
* **The release:** `v0.1.12`.

### The sync of 2026-12-26 (v0.1.13)

From the private tree's commit "The nightmare AI attacks sooner on STRAND
...", the one after v0.1.12's:

* **The nightmare AI** on a human's pad against the CPU at TYPE C and D, on
  STRAND only: two TAX-52s at home first and attack units from 8 at home on,
  not 40. Its games against people are what they were.
* **`NET_GAME_CODE` 18 and the same network id** (`CBD88A3AD14BDBDD`): it
  plays with v0.1.11, v0.1.12 and the server's AI as it is.

* **The sync:** 293 files, the author's name put as "the owner" 242 times;
  two files changed under `hz/`: `src/game/nightmare.c`, `docs/nightmare.md`.
* **The files:** `hz_assets IMAGE` made 719; with the port's own five, 724
  of 724 as proved (`tools/assets.sha256` unchanged). Four headless runs
  (the title, ABGRUND, LOCH, VULKAN against the nightmare AI; 1,500 to
  2,400 frames, the colour check on, no pixel undrawn) end on the private
  build's picture, byte for byte.
* **The build:** `hz`, `hz_headless`, `hz_assets`, `hz_gameid` and the
  release's `HerzogZwei.exe` with no warnings (MSYS2 UCRT64, Q v1.5.4);
  `hz_headless`, `hz_assets`, `hz_gameid`, `hz_server` and `sdl-syntax` with
  gcc on Ubuntu: none either.
* **The package:** unzipped into an empty folder and started from another
  one with a zipped image on its command line, it made the files in its own
  folder (724, the proved ones, no `.part` left) and went on; started again,
  it didn't make them again. SDL's dummy display, so no window was looked at.
* **The leak check** and the owner's words: nothing in the changed files.
* **The release:** `v0.1.13`.

### The sync of 2026-12-27 (v0.1.14)

From the private tree's commit "The arena's games run four hours, not one
...", two after v0.1.13's:

* **The nightmare AI**, on a human's pad against the CPU at TYPE C and D: it
  chases the CPU's jet while that carries a unit, holds its home, no longer
  freezes under the CPU's jet or with its island full, and takes outposts
  left empty. Its games against people are what they were.
* **`hz_arena`** and `hzarena.py` call a game a draw at four hours, not one.
* **`NET_GAME_CODE` 18 and the same network id** (`CBD88A3AD14BDBDD`): it
  plays with v0.1.11 to v0.1.13 and the server's AI as it is.

* **The sync:** 293 files, the author's name put as "the owner" 244 times;
  seven files changed under `hz/`: `src/game/nightmare.c` and `.h`,
  `docs/nightmare.md`, `tools/hz_arena.c`, `hzarena.py`,
  `hzahead_check.py`, `hztakeover.py`.
* **The files:** `hz_assets IMAGE` made 719; with the port's own five, 724
  of 724 as proved (`tools/assets.sha256` unchanged). Four headless runs
  (the title, ABGRUND, STRAND, VULKAN against the nightmare AI; 1,500 to
  2,400 frames, the colour check on, no pixel undrawn) end on the private
  build's picture, byte for byte. Five games of `hz_arena`, the AI on a
  human's pad against the CPU at TYPE C or D (STRAND twice, EISFREI, LOCH,
  ABGRUND; up to 200,000 frames), end as the private build's.
* **The build:** `hz`, `hz_headless`, `hz_assets`, `hz_gameid`, `hz_arena`
  and the release's `HerzogZwei.exe` with no warnings (MSYS2 UCRT64, Q
  v1.5.4); `hz_headless`, `hz_assets`, `hz_gameid`, `hz_server` and
  `sdl-syntax` with gcc on Ubuntu, from the private commit: none either.
* **The package:** unzipped into an empty folder and started from another
  one with a zipped image on its command line, it made the files in its own
  folder (724, the proved ones, no `.part` left) and went on; started again,
  it didn't make them again. SDL's dummy display, so no window was looked at.
* **The leak check** and the owner's words: nothing in the changed files.
* **The release:** `v0.1.14`.

### The sync of 2026-12-27 (v0.1.15)

From the private tree's commit "The nightmare AI wins STRAND against the CPU
at TYPE C and D ...", the next after v0.1.14's:

* **The nightmare AI**, on a human's pad against the CPU at TYPE C and D: on
  STRAND it carries its attack units on the fuel one way and puts them down
  behind the CPU's HQ (153 of 160 games won, for 106); on every map, with
  $8,000 unspent, it buys before it fights and attacks sooner. Its games
  against people are what they were.
* **`NET_GAME_CODE` 18 and the same network id** (`CBD88A3AD14BDBDD`): it
  plays with v0.1.11 to v0.1.14 and the server's AI as it is.

* **The sync:** 293 files, the author's name put as "the owner" 245 times;
  two files changed under `hz/`: `src/game/nightmare.c`, `docs/nightmare.md`.
* **The files:** `hz_assets IMAGE` made 719; with the port's own five, 724
  of 724 as proved (`tools/assets.sha256` unchanged). Four headless runs
  (the title, ABGRUND, STRAND, VULKAN against the nightmare AI; 1,500 to
  2,400 frames, the colour check on) end on the private build's picture,
  byte for byte. Seven whole games of `hz_arena`, the AI on a human's pad
  against the CPU at TYPE C or D (STRAND three times, LOCH, EISFREI,
  ABGRUND, OASE), are the private build's to every count.
* **The build:** `hz`, `hz_headless`, `hz_assets`, `hz_gameid`, `hz_arena`
  and the release's `HerzogZwei.exe` with no warnings (MSYS2 UCRT64, Q
  v1.5.4); `hz_headless`, `hz_assets`, `hz_gameid`, `hz_server` and
  `sdl-syntax` with gcc on Ubuntu, from the private commit: none either.
* **The package:** unzipped into an empty folder and started from another
  one with a zipped image on its command line, it made the files in its own
  folder (724, the proved ones, no `.part` left) and went on; started again,
  it didn't make them again. SDL's dummy display, so no window was looked at.
* **The leak check** and the owner's words: nothing in the changed files; in
  the whole tree the 8 files kept before, and no other.
* **The release:** `v0.1.15`.

## Not yet run or seen

* The windowed game on Linux (a display, the drop and the file dialog)
  and anything on macOS.
* The first-start window's drop and file dialog in the packaged exe: the
  image was given on the command line (the private tree's build showed the
  window and its refusal).

## Next

1. ~~Public when the owner says~~: public (the owner, 2026-11-25).
2. macOS: its job builds on pushes to main; into the release once it has
   been seen to pass and the owner says (the release job's `needs`, its
   downloads and its notes).
3. Each push of the private tree: sync from it, prove again (this file's
   list), then the next tag. `v0.1.1` was the first (2026-11-27), `v0.1.2`
   the next (the same day), `v0.1.3` on 2026-12-04 (`NET_GAME_CODE` 15),
   `v0.1.4` on 2026-12-05 (`NET_GAME_CODE` 16), `v0.1.5` on 2026-12-14
   (still 16: the sprites as pictures, and the Linux build mended),
   `v0.1.6` on 2026-12-22 (still 16: the rest of the sprites, drawn with
   their pictures' own shapes), `v0.1.7` the same day (still 16: the maps as
   pictures), `v0.1.8` after it (still 16: the lettering and the windows as
   pictures), `v0.1.9` on 2026-12-23 (`NET_GAME_CODE` 17: the old tile sheets
   out of the game), `v0.1.10` on 2026-12-24 (still 17: the old sheets no
   longer made), `v0.1.11` on 2026-12-25 (`NET_GAME_CODE` 18: a SUPPLY works
   loose), `v0.1.12` on 2026-12-26 (still 18: the AI's drive tests),
   `v0.1.13` the same day (still 18: the AI on STRAND), `v0.1.14` on
   2026-12-27 (still 18: the AI at TYPE C and D), `v0.1.15` the same day
   (still 18: the AI wins STRAND).

## Open

* The engine's text is the private tree's text: anyone with both could
  tell they are the same work. The private repos' links are secret, which is
  what keeps them apart.
