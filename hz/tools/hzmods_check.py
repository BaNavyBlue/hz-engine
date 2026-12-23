#!/usr/bin/env python3
"""The mods folder (docs/mods.md), through hz_headless: a mod of each kind,
good and broken, each in a mods folder of its own beside the tree's
assets, held to the game with none.

    python3 tools/hzmods_check.py ./hz_headless assets [./hz_gameid]

A case runs the title (900 frames, its song and into the attract demo; or
300, the title screen itself) or a CPU game on ABGRUND (600 frames) in a
scratch folder, with HZ_MODS naming its mods folder, and checks what
the game says (`mods: mods, N in use`, each mod in use named, each one set
aside named) and what it plays and shows: the WAV and the last frame the
same as with no mods folder, or (a good mod) the one it changes different.
A song's mod is its text (read over the game's tracker) or its tracker
(read over both); the tracker's edit plays as the same edit in the text.
(Session 88) A picture's mod (art/) shows where the picture is bound, and
a palette's mod still recolours a screen whose picture was made with the
palette it replaced, as the tiles would. (Session 89) A sprite's picture
too: the jet's shadow, a unit's headings. (Session 90) A sprite's shape is
its picture's; the order menu's unit pictures. (Session 91) A map's blocks
(maps/<map>/blocks.png and what goes with it): painted over they show as
painted, in a colour no palette has, and so do the order menu's radar and
the sea; what moves stands still where it is painted over or blocks.json says
nothing moves. (Session 92) The fonts and the windows (art/fonts/,
art/windows/): each painted over shows where the game draws it -- the order
menu, its frame, panels and radars, the gauges, the loading screen, the
options, an ending and the Esc screen -- and a font recoloured shows too.
WINNER's font takes a whole game to reach: make artcheck paints that one.
(Session 93)
With hz_gameid, the network game's id of a copy of assets/ with one picture
changed: a unit in other colours keeps it, a unit or a mech with another
outline, which PIXELS hits, does not, and the jet's shadow, which nothing
hits, does. (Session 95) The tile sheets the pictures were made from, and a
map's tiles.png, anim.txt and radar.png, are the game's no more: a mod of
one changes nothing, whatever is in it, and is said to.
"""
import hashlib
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import zlib
from concurrent.futures import ThreadPoolExecutor

from PIL import Image

HEADLESS = os.path.abspath(sys.argv[1] if len(sys.argv) > 1
                           else './hz_headless')
ASSETS = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else 'assets')
GAMEID = os.path.abspath(sys.argv[3]) if len(sys.argv) > 3 else None
SCENES = {'title': ([], 900), 'logo': ([], 300),
          'game': (['--map', '0', '--mode', '1'], 600),
          'menu': (['--map', '0', '--mode', '1'], 460,
                   '300:C,303:-,340:R,343:-'),
          'sea': (['--map', '3', '--mode', '5'], 600),
         # (session 92) Escape is the keyboard's; the options from the
         # title; the wide order menu; the radar of what is round the mech
         'esc': (['--map', '0', '--mode', '1'], 330, '', '300:E,303:-'),
         'options': ([], 640, '420:S,426:-'),
         'ending': (['--ending', 'p1'], 520),
         'load': (['--map', '3', '--mode', '5'], 60),
         'wide': (['--map', '3', '--mode', '5'], 420, '300:C,303:-'),
         # P1 flown to where one of the CPU's units is in its reach
         'near': (['--map', '0', '--mode', '1'], 730,
                  '260:UL,540:-,550:C,553:-,580:D,583:-,595:D,598:-,'
                  '610:R,613:-')}
TITLE = 'sound/songs/00_jagd_flieger.txt'
TITLE_TRK = 'sound/songs/00_jagd_flieger.trk'
SONG1 = 'sound/songs/01_the_previous_war.txt'
SONG3 = 'sound/songs/03_there_is_no_time_to_lose.txt'


def md5(path):
    if not os.path.exists(path):
        return None
    with open(path, 'rb') as fh:
        return hashlib.md5(fh.read()).hexdigest()


def magenta(path):
    """(Session 91) Whether the frame shows magenta, which no palette has."""
    if not os.path.exists(path):
        return False
    with Image.open(path) as im:
        return any(c == (255, 0, 255) for _, c in
                   im.convert('RGB').getcolors(1 << 24))


def run(root, scene, mods):
    saves = os.path.join(root, 'saves')
    os.makedirs(saves, exist_ok=True)
    args, frames, *pad = SCENES[scene]
    env = dict(os.environ, HZ_SAVES=saves, HZ_MODS=mods,
               HZ_FRAMES=str(frames),
               HZ_OUT=os.path.join(root, 'last.png'),
               HZ_WAV=os.path.join(root, 'out.wav'))
    for k in ('HZ_KEYS', 'HZ_RAW', 'HZ_PAD1', 'HZ_PAD2', 'HZ_FRAMES_DIR',
              'HZ_DISPLAY'):
        env.pop(k, None)
    if pad and pad[0]:          # (session 90) P1's, held from each frame
        env['HZ_PAD1'] = pad[0]
    if len(pad) > 1:            # (session 92) the keyboard's
        env['HZ_KEYS'] = pad[1]
    p = subprocess.run([HEADLESS, '--assets', ASSETS] + args, env=env,
                       capture_output=True, text=True, cwd=root)
    return (p.returncode, p.stderr, md5(os.path.join(root, 'out.wav')),
            md5(os.path.join(root, 'last.png')),
            magenta(os.path.join(root, 'last.png')))


# -- making mods ---------------------------------------------------------

def put(root, rel, data):
    path = os.path.join(root, 'mods', rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    mode = 'wb' if isinstance(data, bytes) else 'w'
    with open(path, mode, **({} if mode == 'wb' else
                             {'encoding': 'utf-8', 'newline': '\n'})) as fh:
        fh.write(data)


def own(rel, binary=False):
    with open(os.path.join(ASSETS, rel), 'rb' if binary else 'r',
              **({} if binary else {'encoding': 'utf-8'})) as fh:
        return fh.read()


def edited(rel, old, new):
    text = own(rel)
    assert text.count(old) >= 1, (rel, old)
    return text.replace(old, new, 1)


def inverted_palette(rel):
    """The PNG with its PLTE's colours inverted (its CRC made again)."""
    data = bytearray(own(rel, binary=True))
    at = 8
    while at < len(data):
        n = int.from_bytes(data[at:at + 4], 'big')
        kind = bytes(data[at + 4:at + 8])
        if kind == b'PLTE':
            for k in range(at + 8, at + 8 + n):
                data[k] ^= 0xFF
            crc = zlib.crc32(bytes(data[at + 4:at + 8 + n]))
            data[at + 8 + n:at + 12 + n] = crc.to_bytes(4, 'big')
            return bytes(data)
        at += 12 + n
    raise ValueError('%s has no PLTE' % rel)


def big_phrase(notes):
    names = ['C4', 'D4', 'E4', 'F4', 'G4', 'A4', 'B4', 'C5']
    lines = ['', 'phrase 200']
    for _ in range(0, notes, 8):
        lines.append('    ' + '  '.join('%s 24 22 %d' % (names[j], 90 + j)
                                        for j in range(8)))
    return '\n'.join(lines) + '\n'


# the title's first note an octave down; a note that isn't one
GOOD_TITLE = ('volume +6  C5 3 1 99', 'volume +6  C4 3 1 99')
BROKEN_TITLE = ('C5 3 1 96', 'X5 3 1 96')
# the same in its tracker (phrase 0 is fm1's first, played once)
GOOD_TRK = ('C-5 v99 pan left volume +6', 'C-4 v99 pan left volume +6')
BROKEN_TRK = ('C-5 v99 pan left volume +6', 'X-5 v99 pan left volume +6')


def song_good(r):
    put(r, TITLE, edited(TITLE, *GOOD_TITLE))


def song_broken(r):
    put(r, TITLE, edited(TITLE, *BROKEN_TITLE))


def song_broken_and_good(r):
    song_broken(r)
    put(r, SONG1, own(SONG1))


def tracker_good(r):
    put(r, TITLE_TRK, edited(TITLE_TRK, *GOOD_TRK))


def tracker_broken(r):
    put(r, TITLE_TRK, edited(TITLE_TRK, *BROKEN_TRK))


def tracker_and_text(r):
    """The game's tracker as a mod, and the text edited: the tracker wins
    (a mod's tracker, a mod's text, the game's tracker, the game's
    text)."""
    put(r, TITLE_TRK, own(TITLE_TRK))
    song_good(r)


def new_song_file(r):
    put(r, 'sound/sounds.txt',
        edited('sound/sounds.txt', 'song 0 songs/00_jagd_flieger.txt',
               'song 0 songs/my_title.txt'))
    put(r, 'sound/songs/my_title.txt', edited(TITLE, *GOOD_TITLE))


def too_big(r):
    put(r, SONG3, own(SONG3) + big_phrase(7300))
    put(r, SONG1, own(SONG1))


def sounds_broken(r):
    put(r, 'sound/sounds.txt', edited('sound/sounds.txt', 'effects $FA00',
                                      'effects $8010'))


def png_good(r):
    put(r, 'palettes/title.png', inverted_palette('palettes/title.png'))


def png_broken(r):
    put(r, 'palettes/title.png', b'not a png\n')


def rgba_png(w, h, colour):
    """(Session 88) A w x h RGBA PNG all `colour` (4 bytes)."""
    def chunk(kind, data):
        return (len(data).to_bytes(4, 'big') + kind + data
                + zlib.crc32(kind + data).to_bytes(4, 'big'))
    raw = b''.join(b'\0' + colour * w for _ in range(h))
    return (b'\x89PNG\r\n\x1a\n'
            + chunk(b'IHDR', w.to_bytes(4, 'big') + h.to_bytes(4, 'big')
                    + bytes([8, 6, 0, 0, 0]))
            + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))


LOGO_ART = 'art/screens/title_logo/title_logo.png'


def art_good(r):
    """(Session 88) The title logo's picture all magenta: the title shows
    it where the logo is drawn (docs/hackable.md, step 3)."""
    put(r, LOGO_ART, rgba_png(232, 88, b'\xff\x00\xff\xff'))


def art_broken(r):
    put(r, LOGO_ART, rgba_png(8, 8, b'\xff\x00\xff\xff'))


SHADOW_ART = 'art/sprites/jet_shadow/jet_shadow.png'
AMR_ART = ['art/units/amr_51d/amr_51d_heading_%d.png' % d for d in range(5)]


def sprite_good(r):
    """(Session 89) The jet's shadow all magenta: a game shows it under
    P1's jet (docs/hackable.md, step 3, piece 4)."""
    put(r, SHADOW_ART, rgba_png(32, 32, b'\xff\x00\xff\xff'))


def sprite_broken(r):
    put(r, SHADOW_ART, rgba_png(8, 8, b'\xff\x00\xff\xff'))


def unit_good(r):
    """(Session 89) The AMR-51D's five headings all magenta, their team
    masks as they were: the CPU's guards on ABGRUND show it, the pixels
    the masks name in the side's colours."""
    for rel in AMR_ART:
        put(r, rel, rgba_png(24, 24, b'\xff\x00\xff\xff'))


def shadow_colour():
    """(Session 90) Colour 3 of the palette the jet's shadow was made with,
    as a picture shows it (the DAC's levels)."""
    dac = [0, 52, 87, 116, 144, 172, 206, 255]
    made = json.loads(own('art/sprites/jet_shadow/jet_shadow.json'))
    c = int(made['palette'][3][1:], 16)
    return bytes([dac[c >> 1 & 7], dac[c >> 5 & 7], dac[c >> 9 & 7], 255])


def sheet_good(r):
    """(Session 90) The shadow's 16 tiles a solid square of colour 3 in the
    HUD's tile sheet, which (session 95) the game doesn't read."""
    group = [g for g in json.loads(own('tiles/hud.json'))['groups']
             if g['tile'] == '$570'][0]
    sheet = Image.open(io.BytesIO(own('tiles/hud.png', binary=True)))
    sheet.paste(3, (group['x'], group['y'], group['x'] + 32,
                    group['y'] + 32))
    out = io.BytesIO()
    sheet.save(out, 'PNG')
    put(r, 'tiles/hud.png', out.getvalue())


def sprite_shape(r):
    """(Session 90) A square of that colour as the shadow's picture."""
    put(r, SHADOW_ART, rgba_png(32, 32, shadow_colour()))


def sheet_and_sprite(r):
    sheet_good(r)
    sprite_good(r)


MENU_ART = ['art/menu/unit_picture/unit_picture_%s.png' % n
            for n in ('infantry', 'tax_52', 'st_57u', 'fwa')]


def menu_good(r):
    """(Session 90) The order menu's own unit pictures magenta squares: the
    TAX-52's is one press right of the AMR-51D the menu opens at."""
    for rel in MENU_ART:
        put(r, rel, rgba_png(24, 24, b'\xff\x00\xff\xff'))


MAP0 = 'maps/0_abgrund/'
SEA = 'maps/3_strand/'


def png_bytes(img):
    out = io.BytesIO()
    img.save(out, 'PNG')
    return out.getvalue()


def blocks_good(r):
    """(Session 91) Every block of ABGRUND magenta."""
    put(r, MAP0 + 'blocks.png', rgba_png(512, 1024, b'\xff\x00\xff\xff'))


def blocks_broken(r):
    put(r, MAP0 + 'blocks.png', rgba_png(8, 8, b'\xff\x00\xff\xff'))


def tiles_good(r):
    """(Session 91) Colour 5 for colour 7 in the map's tiles, which (session
    95) the game doesn't read."""
    sheet = Image.open(io.BytesIO(own(MAP0 + 'tiles.png', binary=True)))
    pal = sheet.getpalette()
    sheet = sheet.point([5 if i == 7 else i for i in range(256)])
    sheet.putpalette(pal)
    put(r, MAP0 + 'tiles.png', png_bytes(sheet))


def blocks_recoloured(r):
    """(Session 91) The same change in the blocks' pictures."""
    dac = [0, 52, 87, 116, 144, 172, 206, 255]
    made = [int(c[1:], 16) for c in
            json.loads(own(MAP0 + 'blocks.json'))['palette']]
    rgba = [bytes([dac[c >> 1 & 7], dac[c >> 5 & 7], dac[c >> 9 & 7], 255])
            for c in made]
    for name in ('blocks.png', 'anim.png'):
        img = Image.open(io.BytesIO(own(MAP0 + name, binary=True)))
        px = img.tobytes()
        px = b''.join(rgba[5] if px[i:i + 4] == rgba[7] else px[i:i + 4]
                      for i in range(0, len(px), 4))
        put(r, MAP0 + name, png_bytes(Image.frombytes('RGBA', img.size, px)))


def radar_good(r):
    """(Session 91) ABGRUND's radar, which the order menu shows."""
    put(r, RADAR_ART, rgba_png(64, 64, b'\xff\x00\xff\xff'))


RADAR_ART = 'art/radar/0_abgrund/0_abgrund.png'


def sea_good(r):
    """(Session 91) What moves on STRAND magenta, at every step."""
    size = json.loads(own(SEA + 'blocks.json'))['anim']['size']
    put(r, SEA + 'anim.png', rgba_png(*size, b'\xff\x00\xff\xff'))


def sea_still(r):
    """(Session 91) Nothing moves on STRAND."""
    desc = json.loads(own(SEA + 'blocks.json'))
    del desc['anim']
    put(r, SEA + 'blocks.json', json.dumps(desc))


def sea_broken(r):
    """(Session 91) A piece that shows a picture there isn't."""
    desc = json.loads(own(SEA + 'blocks.json'))
    desc['anim']['pieces'][0][0] = 999
    put(r, SEA + 'blocks.json', json.dumps(desc))


def sea_painted(r):
    """(Session 91) STRAND's blocks painted over, what moves with them."""
    put(r, SEA + 'blocks.png', rgba_png(512, 1024, b'\xff\x00\xff\xff'))


def sea_painted_still(r):
    sea_painted(r)
    sea_still(r)


def json_broken(r):
    put(r, 'data/units.json', own('data/units.json') + '\n}\n')


def json_refused(r):
    put(r, 'data/units.json', '{"units": []}\n')


def map_good(r):
    put(r, 'maps/0_abgrund/palette.png',
        inverted_palette('maps/0_abgrund/palette.png'))


def map_broken(r):
    put(r, 'maps/0_abgrund/layout.tmx', '<map>nothing</map>\n')


def unread(r):
    put(r, 'notes.txt', 'not a file the game reads\n')
    put(r, 'sound/songs/99_spare.txt', 'song  volume 80\n')


# -- (session 92) the fonts and the windows ------------------------------

MAGENTA = b'\xff\x00\xff\xff'
FONT_ART = 'art/fonts/game/game.png'
MENU_FONT_ART = 'art/fonts/menu/menu.png'
STORY_FONT_ART = 'art/fonts/story/story.png'
DOT_ART = ['art/sprites/radar_dot/radar_dot_%s.png' % n for n in ('p1', 'p2')]


def painted(*rels):
    """Every pixel each picture draws magenta."""
    def setup(r):
        for rel in rels:
            img = Image.open(io.BytesIO(own(rel, binary=True)))
            solid = Image.new('RGBA', img.size, tuple(MAGENTA))
            out = Image.new('RGBA', img.size, (0, 0, 0, 0))
            out.paste(solid, (0, 0), img.getchannel('A'))
            put(r, rel, png_bytes(out))
    return setup


def font_broken(r):
    put(r, FONT_ART, rgba_png(8, 8, MAGENTA))


def font_sheet(r):
    """The font's tile sheet with its cyan (colour 8) made colour 3."""
    img = Image.open(io.BytesIO(own('tiles/font.png', binary=True)))
    img.putdata([3 if i == 8 else i for i in img.tobytes()])
    put(r, 'tiles/font.png', png_bytes(img))


def font_recoloured(r):
    """The same recolouring of its picture."""
    pal = Image.open(io.BytesIO(own('tiles/font.png',
                                    binary=True))).getpalette()
    old, new = (tuple(pal[c * 3:c * 3 + 3]) + (255,) for c in (8, 3))
    img = Image.open(io.BytesIO(own(FONT_ART, binary=True)))
    px = img.load()
    for y in range(img.height):
        for x in range(img.width):
            if px[x, y] == old:
                px[x, y] = new
    put(r, FONT_ART, png_bytes(img))


def menu_font_sheet(r):
    """The options' tile sheet with its white (colour 15) made colour 5."""
    img = Image.open(io.BytesIO(own('title/menu_font.png', binary=True)))
    img.putdata([5 if i == 15 else i for i in img.tobytes()])
    put(r, 'title/menu_font.png', png_bytes(img))


# (Session 95) What the game read until its pictures took their place
# (src/game/assets.c, old_sheets_say).
OLD_FILES = ['tiles/%s.png' % n for n in ('mech', 'sprites', 'hud',
                                          'order_icons', 'font')] + [
    'title/%s.png' % n for n in ('tank_photo', 'title_logo', 'sega_logo',
                                 'copyright', 'menu_font', 'winner_font',
                                 'tank_photo2')] + [
    'ending/%s.png' % n for n in ('still_life', 'grave', 'forest', 'ende',
                                  'story_font')] + [
    'maps/%s/%s' % (m, n) for m in ('0_abgrund', '1_vulkan', '2_loch',
                                    '3_strand', '4_stadt', '5_eisfrei',
                                    '6_waldung', '7_oase')
    for n in ('tiles.png', 'anim.txt', 'radar.png')]


def old_files(r):
    """(Session 95) Each of them, with nothing in it the game could read."""
    for rel in OLD_FILES:
        put(r, rel, 'not a picture\n')


def nothing(r):
    pass


# name, scene, setup, in use, set aside, what differs from no mods
# ('' nothing, 'wav', 'png', a case whose WAV it must equal: '=name', or
# whose last frame: '@name'; session 91: 'magenta', the last frame, which
# must show it)
CASES = [
    ('empty', 'title', nothing, [], [], ''),
    ('song', 'title', song_good, [TITLE], [], 'wav'),
    ('song_broken', 'title', song_broken, [], [TITLE], ''),
    ('song_broken_and_good', 'title', song_broken_and_good, [SONG1], [TITLE],
     ''),
    ('tracker', 'title', tracker_good, [TITLE_TRK], [], '=song'),
    ('tracker_broken', 'title', tracker_broken, [], [TITLE_TRK], ''),
    ('tracker_and_text', 'title', tracker_and_text, [TITLE_TRK], [], ''),
    ('new_song_file', 'title', new_song_file,
     ['sound/sounds.txt', 'sound/songs/my_title.txt'], [], '=song'),
    ('song_too_big', 'title', too_big, [], [SONG3, SONG1], ''),
    ('sounds_broken', 'title', sounds_broken, [], ['sound/sounds.txt'], ''),
    ('png', 'logo', png_good, ['palettes/title.png'], [], 'png'),
    ('png_broken', 'title', png_broken, [], ['palettes/title.png'], ''),
    ('art', 'logo', art_good, [LOGO_ART], [], 'png'),
    ('art_broken', 'logo', art_broken, [], [LOGO_ART], ''),
    ('sprite', 'game', sprite_good, [SHADOW_ART], [], 'png'),
    ('sprite_broken', 'game', sprite_broken, [], [SHADOW_ART], ''),
    ('unit', 'game', unit_good, AMR_ART, [], 'png'),
    ('sheet', 'game', sheet_good, [], [], ''),
    ('sprite_shape', 'game', sprite_shape, [SHADOW_ART], [], 'png'),
    ('sheet_and_sprite', 'game', sheet_and_sprite, [SHADOW_ART], [],
     '@sprite'),
    ('old_files', 'game', old_files, [], [], ''),
    ('old_files_title', 'title', old_files, [], [], ''),
    ('menu', 'menu', menu_good, MENU_ART, [], 'png'),
    ('blocks', 'game', blocks_good, [MAP0 + 'blocks.png'], [], 'magenta'),
    ('blocks_broken', 'game', blocks_broken, [], [MAP0 + 'blocks.png'], ''),
    ('tiles', 'game', tiles_good, [], [], ''),
    ('blocks_recoloured', 'game', blocks_recoloured,
     [MAP0 + 'blocks.png', MAP0 + 'anim.png'], [], 'png'),
    ('radar', 'menu', radar_good, [RADAR_ART], [], 'magenta'),
    ('sea', 'sea', sea_good, [SEA + 'anim.png'], [], 'magenta'),
    ('sea_still', 'sea', sea_still, [SEA + 'blocks.json'], [], 'png'),
    ('sea_broken', 'sea', sea_broken, [], [SEA + 'blocks.json'], ''),
    ('sea_painted', 'sea', sea_painted, [SEA + 'blocks.png'], [], 'magenta'),
    ('sea_painted_still', 'sea', sea_painted_still,
     [SEA + 'blocks.png', SEA + 'blocks.json'], [], '@sea_painted'),
    ('font', 'menu', painted(FONT_ART), [FONT_ART], [], 'magenta'),
    ('font_esc', 'esc', painted(FONT_ART), [FONT_ART], [], 'magenta'),
    ('font_broken', 'menu', font_broken, [], [FONT_ART], ''),
    ('font_sheet', 'menu', font_sheet, [], [], ''),
    ('font_recoloured', 'menu', font_recoloured, [FONT_ART], [], 'png'),
    ('font_sheet_esc', 'esc', font_sheet, [], [], ''),
    ('font_recoloured_esc', 'esc', font_recoloured, [FONT_ART], [], 'png'),
    ('menu_font', 'options', painted(MENU_FONT_ART), [MENU_FONT_ART], [],
     'magenta'),
    ('menu_font_sheet', 'options', menu_font_sheet, [], [], ''),
    ('story_font', 'ending', painted(STORY_FONT_ART), [STORY_FONT_ART], [],
     'magenta'),
] + [
    (name, scene, painted(*rels), rels, [], 'magenta')
    for name, scene, rels in (
        ('frame', 'menu', ['art/windows/frame/frame.png']),
        ('gauge', 'game', ['art/windows/gauge/gauge.png']),
        ('side_panel', 'wide', ['art/windows/side_panel/side_panel.png']),
        ('loading', 'load', ['art/windows/loading/loading.png']),
        ('radar_blank', 'near', ['art/radar/blank/blank.png']),
        ('radar_dot', 'near', DOT_ART))
] + [
    ('json_broken', 'game', json_broken, [], ['data/units.json'], ''),
    ('json_refused', 'game', json_refused, [], ['data/units.json'], ''),
    ('map', 'game', map_good, ['maps/0_abgrund/palette.png'], [], 'png'),
    ('map_broken', 'game', map_broken, [], ['maps/0_abgrund/layout.tmx'],
     ''),
    ('unread', 'title', unread, [], [], ''),
]

# (Session 95) The cases with files that change nothing now, and are named.
UNREAD = {'sheet': ['tiles/hud.png'], 'sheet_and_sprite': ['tiles/hud.png'],
          'tiles': [MAP0 + 'tiles.png'], 'font_sheet': ['tiles/font.png'],
          'font_sheet_esc': ['tiles/font.png'],
          'menu_font_sheet': ['title/menu_font.png'],
          'old_files': OLD_FILES, 'old_files_title': OLD_FILES}


def recoloured(img):
    """(Session 93) Every pixel drawn magenta, the outline as it was."""
    img.putdata([(255, 0, 255, 255) if p[3] else p for p in img.getdata()])


def squared(img):
    """(Session 93) Drawn all over: another outline."""
    img.paste((255, 0, 255, 255), (0, 0, img.width, img.height))


# name, picture, what is done to it, whether the id stays
IDS = [
    ('id_recoloured', AMR_ART[0], recoloured, True),
    ('id_unit', AMR_ART[0], squared, False),
    ('id_mech', 'art/sprites/mech/mech_00.png', squared, False),
    ('id_missile', 'art/sprites/missile/missile_p1_heading_0.png', squared,
     False),
    ('id_shadow', SHADOW_ART, squared, True),
]


def ids(top):
    """(Session 93) IDS on one copy of assets/, a picture at a time.
    How many fail."""
    copy = os.path.join(top, 'ids')
    shutil.copytree(ASSETS, copy)

    def game_id():
        p = subprocess.run([GAMEID, copy], capture_output=True, text=True)
        return p.stdout.split()[0] if p.returncode == 0 else None

    stock = game_id()
    failures = 0
    for name, rel, change, stays in IDS:
        path = os.path.join(copy, rel)
        with Image.open(path) as im:
            img = im.convert('RGBA')
        change(img)
        img.save(path)
        got = game_id()
        shutil.copyfile(os.path.join(ASSETS, rel), path)
        ok = stock is not None and got is not None and (got == stock) == stays
        print('%-22s %s  %s, %s' % (name, 'ok' if ok else 'FAILED', got,
                                    'the stock id' if got == stock
                                    else 'not the stock id'))
        failures += not ok
    return failures


def main():
    top = tempfile.mkdtemp(prefix='hzmods_')
    try:
        def base(scene):
            d = os.path.join(top, 'none_' + scene)
            os.makedirs(d)
            return run(d, scene, '')

        def case(c):
            name, scene, setup = c[:3]
            d = os.path.join(top, name)
            os.makedirs(d)
            setup(d)
            return run(d, scene, 'mods'), os.path.exists(
                os.path.join(d, 'mods', 'README.txt'))

        with ThreadPoolExecutor(max_workers=min(4, os.cpu_count() or 4)) as pool:
            bases = dict(zip(SCENES, pool.map(base, SCENES)))
            results = list(pool.map(case, CASES))
        failures = 0
        for scene, (code, err, wav, png, magenta_too) in bases.items():
            ok = code == 0 and 'mods:' not in err and wav and png
            ok = ok and not magenta_too
            ok = ok and not os.path.exists(os.path.join(top, 'none_' + scene,
                                                        'mods'))
            print('%-22s %s  no mods folder (HZ_MODS ""): %s'
                  % ('none (' + scene + ')', 'ok' if ok else 'FAILED',
                     'nothing said or written' if ok else err.strip()))
            failures += not ok
        by_name = {c[0]: r for c, r in zip(CASES, results)}
        for c, ((code, err, wav, png, shows), readme) in zip(CASES,
                                                             results):
            name, scene, _, in_use, aside, differs = c
            bwav, bpng = bases[scene][2], bases[scene][3]
            why = []
            if code != 0:
                why.append('exit %d' % code)
            if not readme:
                why.append('no README.txt')
            if 'mods: mods, %d in use' % len(in_use) not in err:
                why.append('not "%d in use"' % len(in_use))
            for rel in in_use:
                if 'mods: mods/%s in place of' % rel not in err:
                    why.append('%s not named in use' % rel)
            for rel in aside:
                if 'mods: mods/%s set aside' % rel not in err:
                    why.append('%s not set aside' % rel)
            unread_now = UNREAD.get(name, [])   # (session 95)
            for rel in unread_now:
                if 'mods: mods/%s changes nothing' % rel not in err:
                    why.append('%s not said to change nothing' % rel)
            if err.count(' changes nothing: ') != len(unread_now):
                why.append('%d said to change nothing, not %d'
                           % (err.count(' changes nothing: '),
                              len(unread_now)))
            if err.count(' set aside: ') != len(aside):
                why.append('%d set aside, not %d'
                           % (err.count(' set aside: '), len(aside)))
            if differs.startswith('='):
                if wav != by_name[differs[1:]][0][2]:
                    why.append('the WAV is not %s\'s' % differs[1:])
            elif (wav != bwav) != (differs == 'wav'):
                why.append('the WAV %s' % ('is the same' if wav == bwav
                                           else 'differs'))
            if differs.startswith('@'):         # (session 90)
                if png != by_name[differs[1:]][0][3] or png == bpng:
                    why.append('the last frame is not %s\'s' % differs[1:])
            elif (png != bpng) != (differs in ('png', 'magenta')):
                why.append('the last frame %s' % ('is the same' if png == bpng
                                                  else 'differs'))
            if differs == 'magenta' and not shows:      # (session 91)
                why.append('the last frame shows no magenta')
            said = '; '.join(l for l in err.splitlines()
                             if l.startswith(('mods:', 'songtext:', 'assets:',
                                              'png:', 'json:'))
                             and 'in use' not in l)
            print('%-22s %s  %s' % (name, 'ok' if not why else 'FAILED',
                                    '; '.join(why) if why else
                                    (said or 'nothing set aside')[:150]))
            if why:
                failures += 1
                print('    ' + err.strip().replace('\n', '\n    '))
        total = len(CASES) + len(SCENES)
        if GAMEID is not None:          # (session 93)
            failures += ids(top)
            total += len(IDS)
        print('%d of %d agree' % (total - failures, total))
        return 1 if failures else 0
    finally:
        shutil.rmtree(top, ignore_errors=True)


if __name__ == '__main__':
    sys.exit(main())
