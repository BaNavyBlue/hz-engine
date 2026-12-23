"""(Half B of docs/hackable.md's step 1) The original's side of the rule
tools/video_vdp.c keeps for the port: what the checks compare of the
cartridge's VDP, now that the port's draw layer (src/core/video.h) keeps
no sprite table.

VRAM is compared where it holds cells and the scroll (Cells): planes A and
B and the window, and the first four bytes of the H scroll table, where the
registers of the screen in use put them (register 5: $68 the game's, $6C
the menus'). (Session 95) Not the tiles, which the port hasn't: it draws
pictures, and the drawn screen is compared for them (tools/hzscreen.py).
Radar_UploadPage puts the order menu's radar in the planes' unseen cells: a
byte it wrote last is a tile's too, until anything else writes it. All that
isn't compared is taken as 0. (Until session 95 all of VRAM was, but the
sprite tables.)

The sprites are compared as they are drawn (sprites_crc): the table in
use, walked by its links from sprite 0 (80 at most, to a link of 0 or past
79); for each sprite with a line on the screen at or below the first its
group is drawn from: its x and y (screen pixels, big-endian), its width
and height in tiles, its cell word, its colour table (the size word's top
four bits: 0 on the cartridge) and that first line, CRC-32 of them all.
The first line is 0, but for the sprites after sprite 5 when sprite 5
ended the list until HBlank linked the rest on (the HUD strip holding the
game's sprites back): line 32.

(Session 81, docs/hackable.md step 1) The port draws every sprite the game
asks for: no 80-sprite table, no multiplexer's window. So where the game's
table took its window of the list from v_sprite_list (VDP_UploadSprites'
DMA to $D050), the walk, come to sprite $A, goes on through the whole list
as the game built it (`listed`: v_sprite_list's entries up to
v_sprite_count, read as that DMA ran), not the 70 the window let through.
"""

import struct
import zlib

TABLES = {0x68: 0xD000, 0x6C: 0xD800}
CELLS = {0x68: ((0xC000, 0xD000), (0xD400, 0xD404), (0xE000, 0x10000)),
         0x6C: ((0xDC00, 0xDC04), (0xE000, 0x10000))}
SPRITES = 80
HUD_LINES = 32
SCREEN_H = 224


class Cells:
    """Which bytes of VRAM hold cells and the scroll. The VDP model calls
    wrote(addr) for each byte it writes, with `tiles` set while
    Radar_UploadPage runs (radar_routine), and table(value) for each write
    of register 5."""

    def __init__(self, reg5=0):
        self.tile = bytearray(0x10000)
        self.reg5 = reg5
        self.tiles = 0

    def table(self, reg5):
        self.reg5 = reg5

    def wrote(self, a):
        self.tile[a] = self.tiles

    def vram(self, vram):
        """VRAM as the checks compare it: the other bytes as 0."""
        out = bytearray(0x10000)
        for lo, hi in CELLS.get(self.reg5, ()):
            out[lo:hi] = vram[lo:hi]
            if 1 in self.tile[lo:hi]:
                for a in range(lo, hi):
                    if self.tile[a]:
                        out[a] = 0
        return out

    def crc(self, vram):
        return zlib.crc32(bytes(self.vram(vram))) & 0xFFFFFFFF


def radar_routine(sym):
    """Radar_UploadPage's addresses: from its label to the next routine's."""
    lo = sym['Radar_UploadPage']
    return lo, min(a for n, a in sym.items() if a > lo and '.' not in n)


def link5(vram, reg5):
    """Sprite 5's link in the table in use; None without one."""
    at = TABLES.get(reg5)
    if at is None:
        return None
    return vram[at + 5 * 8 + 3] & 0x7F


LIST_AT = 10        # the window's first sprite ($D050 in the game's table)


def one(words, first, out):
    w0, w1, w2, w3 = words
    x = (w3 & 0x1FF) - 128
    y = (w0 & 0x1FF) - 128
    w = ((w1 >> 10) & 3) + 1
    h = ((w1 >> 8) & 3) + 1
    if y + h * 8 > first and y < SCREEN_H:
        out.append((x, y, w, h, w2, w1 >> 12, first))


def sprites(vram, reg5, cut, listed=None):
    """The sprites as drawn: (x, y, w, h, cell word, colours, first line)
    each. `cut`: sprite 5 ended the list before HBlank (link5 was 0).
    `listed`: the game's whole list (4 words an entry) when the game's
    table took its window from it: the walk goes through all of it from
    sprite $A on."""
    at = TABLES.get(reg5)
    out = []
    if at is None:
        return out
    i = 0
    first = 0
    for _ in range(SPRITES):
        if i == LIST_AT and listed is not None and at == TABLES[0x68]:
            for words in listed:
                one(words, first, out)
            break
        o = at + i * 8
        words = struct.unpack('>4H', bytes(vram[o:o + 8]))
        one(words, first, out)
        if i == 5 and cut:
            first = HUD_LINES
        link = words[1] & 0x7F
        if link == 0 or link >= SPRITES:
            break
        i = link
    return out


def sprites_crc(vram, reg5, cut, listed=None):
    b = b''.join(struct.pack('>hhBBHBH', *s)
                 for s in sprites(vram, reg5, cut, listed))
    return zlib.crc32(b) & 0xFFFFFFFF
