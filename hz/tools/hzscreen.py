"""(Session 94) The original's screen, drawn from its video memory, for the
checks that run the original's code: what the cartridge would show, to
hold the port's to (docs/hackable.md, step 3, piece 7). The port draws from
its pictures (src/core/video.h) and keeps no tiles, so its drawing is
compared where it counts, on the screen, in colour.

screen(...) composes the VDP's planes A and B, the window and the sprites
(tools/hzlayer.py's: every one the game asks for, with no limit a line and
no flicker, as the port draws them) into 320 x 224 palette entries;
colours() puts them through the DAC's ladder; crc() is the CRC-32 of the
frame's RGB bytes, which tools/video_vdp.c prints for the port's frame.

Only what the game's two screens use is here: 64 x 32 planes, full-screen
scroll, 4 palette lines, H40. Anything else stops the check.
"""

import zlib

import numpy as np

WIDTH, HEIGHT = 320, 224
LADDER = np.array([0, 52, 87, 116, 144, 172, 206, 255], np.uint8)

_X = np.arange(WIDTH)
_Y = np.arange(HEIGHT)


def _tiles(vram):
    """VRAM as 2048 tiles of 8 x 8 colours."""
    b = np.frombuffer(bytes(vram), np.uint8).reshape(2048, 8, 4)
    out = np.empty((2048, 8, 8), np.uint8)
    out[:, :, 0::2] = b >> 4
    out[:, :, 1::2] = b & 0x0F
    return out


def _plane(vram, tiles, base):
    """The 64 x 32 cells at `base`: 256 x 512 palette entries (0 clear) and
    each pixel's priority."""
    w = np.frombuffer(bytes(vram[base:base + 0x1000]), '>u2').reshape(32, 64)
    px = tiles[w & 0x7FF]                       # 32, 64, 8, 8
    hf = (w & 0x0800) != 0
    vf = (w & 0x1000) != 0
    if hf.any():
        px[hf] = px[hf][:, :, ::-1]
    if vf.any():
        px[vf] = px[vf][:, ::-1, :]
    line = (((w >> 13) & 3) * 16).astype(np.uint8)[:, :, None, None]
    px = np.where(px != 0, px + line, 0).astype(np.uint8)
    prio = np.broadcast_to(((w & 0x8000) != 0)[:, :, None, None], px.shape)
    return (px.transpose(0, 2, 1, 3).reshape(256, 512),
            prio.transpose(0, 2, 1, 3).reshape(256, 512))


def _scrolled(vram, tiles, regs, vsram, plane):
    base = ((regs[4] & 0x07) << 13) if plane else ((regs[2] & 0x38) << 10)
    px, prio = _plane(vram, tiles, base)
    h = ((regs[13] & 0x3F) << 10) + plane * 2
    sx = (_X - ((vram[h] << 8) | vram[h + 1])) & 511
    sy = (_Y + vsram[plane]) & 255
    at = np.ix_(sy, sx)
    return px[at], prio[at]


def _window(regs):
    """Where the window shows in place of plane A."""
    rows, cols = regs[18] & 0x1F, (regs[17] & 0x1F) * 2
    down = (_Y >> 3) >= rows if regs[18] & 0x80 else (_Y >> 3) < rows
    right = (_X >> 3) >= cols if regs[17] & 0x80 else (_X >> 3) < cols
    return down[:, None] | right[None, :]


def _sprites(tiles, sprites):
    """The sprites (hzlayer.sprites' tuples, the first on top)."""
    px = np.zeros((HEIGHT, WIDTH), np.uint8)
    prio = np.zeros((HEIGHT, WIDTH), bool)
    for x, y, w, h, word, _, first in reversed(sprites):
        x0, x1 = max(x, 0), min(x + w * 8, WIDTH)
        y0, y1 = max(y, first), min(y + h * 8, HEIGHT)
        if x0 >= x1 or y0 >= y1:
            continue
        t = ((word & 0x7FF) + np.arange(w * h)) & 0x7FF
        art = (tiles[t].reshape(w, h * 8, 8).transpose(1, 0, 2)
               .reshape(h * 8, w * 8))
        if word & 0x0800:
            art = art[:, ::-1]
        if word & 0x1000:
            art = art[::-1]
        art = art[y0 - y:y1 - y, x0 - x:x1 - x]
        on = art != 0
        px[y0:y1, x0:x1][on] = art[on] + ((word >> 13) & 3) * 16
        prio[y0:y1, x0:x1][on] = (word & 0x8000) != 0
    return px, prio


def screen(vram, regs, vsram, sprites):
    """The frame as palette entries, 224 x 320."""
    back = regs[7] & 0x3F
    if not regs[1] & 0x40:
        return np.full((HEIGHT, WIDTH), back, np.uint8)
    if regs[16] != 0x01 or regs[11] & 7 or regs[0] & 0x20:
        raise SystemExit('hzscreen: a screen layout not modelled: registers '
                         + ' '.join('%02X' % r for r in regs))
    tiles = _tiles(vram)
    a, ap = _scrolled(vram, tiles, regs, vsram, 0)
    b, bp = _scrolled(vram, tiles, regs, vsram, 1)
    w, wp = _plane(vram, tiles, (regs[3] & 0x3C) << 10)
    inside = _window(regs)
    a = np.where(inside, w[:HEIGHT, :WIDTH], a)
    ap = np.where(inside, wp[:HEIGHT, :WIDTH], ap)
    s, sp = _sprites(tiles, sprites)
    out = np.full((HEIGHT, WIDTH), back, np.uint8)
    for px, on in ((b, b != 0), (a, a != 0), (s, s != 0),
                   (b, (b != 0) & bp), (a, (a != 0) & ap),
                   (s, (s != 0) & sp)):
        out[on] = px[on]
    return out


def shows(regs, vram, vsram, addresses, tiles=()):
    """The pixels (224 x 320, true) with a cell of `addresses` (VRAM bytes)
    or one drawn with a tile of `tiles` on them, in plane B or in plane A or
    the window over it."""
    held = np.zeros(0x10000, bool)
    held[list(addresses)] = True
    named = np.zeros(2048, bool)
    named[list(tiles)] = True

    def cells(base):
        w = np.frombuffer(bytes(vram[base:base + 0x1000]), '>u2')
        c = (held[base:base + 0x1000].reshape(32, 64, 2).any(axis=2)
             | named[w & 0x7FF].reshape(32, 64))
        return c.repeat(8, axis=0).repeat(8, axis=1)

    def at(base, plane):
        h = ((regs[13] & 0x3F) << 10) + plane * 2
        return cells(base)[np.ix_((_Y + vsram[plane]) & 255,
                                  (_X - ((vram[h] << 8) | vram[h + 1]))
                                  & 511)]
    a = np.where(_window(regs),
                 cells((regs[3] & 0x3C) << 10)[:HEIGHT, :WIDTH],
                 at((regs[2] & 0x38) << 10, 0))
    return a | at((regs[4] & 0x07) << 13, 1)


def colours(px, cram):
    """The entries through CRAM and the ladder: 224 x 320 x 3."""
    c = np.array(cram, np.uint16)
    lut = np.stack([LADDER[(c >> 1) & 7], LADDER[(c >> 5) & 7],
                    LADDER[(c >> 9) & 7]], axis=1)
    return lut[px]


def crc(vram, regs, vsram, cram, sprites):
    return zlib.crc32(colours(screen(vram, regs, vsram, sprites),
                              cram).tobytes()) & 0xFFFFFFFF


def rgb(v, sprites):
    """A checker's Vdp's screen, 3 bytes a pixel, as the port's tools write
    theirs after VRAM in a dump."""
    return colours(screen(v.vram, v.regs, v.vsram, sprites),
                   v.cram).tobytes()


def dumped(ours, theirs):
    """Where the screens after two dumps' VRAM differ."""
    o, t = (np.frombuffer(d[0x10000:], np.uint8).reshape(HEIGHT, WIDTH, 3)
            for d in (ours, theirs))
    return first_difference(o, t)


def first_difference(ours, theirs):
    """Where two frames' RGB (224 x 320 x 3) first differ, in words."""
    at = np.argwhere((ours != theirs).any(axis=2))
    if len(at) == 0:
        return 'the screens are the same'
    y, x = at[0]
    return ('%d pixels differ, the first (%d, %d): port %02X%02X%02X, '
            'original %02X%02X%02X; within x %d-%d, y %d-%d'
            % ((len(at), x, y) + tuple(ours[y, x]) + tuple(theirs[y, x])
               + (at[:, 1].min(), at[:, 1].max(), at[:, 0].min(),
                  at[:, 0].max())))
