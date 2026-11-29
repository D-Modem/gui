#!/usr/bin/env python3
"""Makes the icons of the notification area (the tray), as pixel art in
the 16-colour VGA palette. A computer is a CRT monitor on a desktop
case:

  windows/res/tray-net-TR.ico  a call is connected: two computers, the
                               back one lights when data goes out (T=1)
                               and the front one lights when data comes
                               in (R=1)
  windows/res/tray-dial-N.ico  a call starts (dialling, ringing,
                               answering): a computer with signal arcs,
                               N (0 to 2) is the frame of the animation

Each icon has 16 and 32 pixels (32 is the 16 pixel art at 2x), in 256
colours (Windows 9x) and 32-bit colour with alpha. With no call, the tray
shows the app icon (dmodem.ico)."""
import io
import os
import struct

from PIL import Image

from icons import dib_8, dib_32

ROOT = os.path.join(os.path.dirname(__file__), '..')
RES = os.path.join(ROOT, 'windows', 'res')

# the colours of the 16-colour VGA palette, as Windows 9x shows icons
INK = (0, 0, 0, 255)
SHADE = (128, 128, 128, 255)
FACE = (192, 192, 192, 255)
LIGHT = (255, 255, 255, 255)
DARK_GREEN = (0, 128, 0, 255)
GREEN = (0, 255, 0, 255)
NAVY = (0, 0, 128, 255)
OLIVE = (128, 128, 0, 255)
YELLOW = (255, 255, 0, 255)
RED = (255, 0, 0, 255)
MAROON = (128, 0, 0, 255)

# A computer of 9 x 11 pixels: a CRT monitor on a desktop case with a
# power light. The screen is 5 x 4 pixels (about 4:3). The bezel is
# black above and at the left of the screen, so the screen looks sunk. K ink, S shade, F face, W light, C screen, P power light,
# . clear.
UNIT = [
    '.SSSSSSS.',
    'SKKKKKKFK',
    'SKCCCCCFK',
    'SKCCCCCFK',
    'SKCCCCCFK',
    'SKCCCCCFK',
    'SFFFFFFFK',
    '.KKKKKKK.',
    'WWWWWWWWS',
    'FPFFFFFFK',
    'KKKKKKKKK',
]


def computer(img, x, y, dark, lit=None):
    """Draws a computer (UNIT) with its top left corner at (x, y). The
    screen has the colour dark. When lit is set, the screen is a
    checkerboard of lit and white, as a screen that shows data."""
    colours = {'K': INK, 'S': SHADE, 'F': FACE, 'W': LIGHT,
               'P': GREEN}
    for dy, row in enumerate(UNIT):
        for dx, ch in enumerate(row):
            c = colours.get(ch)
            if ch == 'C':
                if lit:
                    c = lit if (dx + dy) % 2 == 0 else LIGHT
                else:
                    c = dark
            if c:
                img.putpixel((x + dx, y + dy), c)


def cable(img):
    """Draws the cable from the back computer to the front computer."""
    for p in [(9, 2), (10, 2), (11, 2), (12, 2), (12, 3), (12, 4)]:
        img.putpixel(p, NAVY)


def net(tx, rx):
    """Draws the icon of a connected call: the back computer lit for
    data out (tx), the front computer lit for data in (rx)."""
    img = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
    cable(img)
    computer(img, 0, 0, DARK_GREEN, GREEN if tx else None)
    computer(img, 7, 5, DARK_GREEN, GREEN if rx else None)
    return img


# the pixels of the three signal arcs, from the nearest
ARCS = [
    [(10, 4), (11, 5), (11, 6), (10, 7)],
    [(11, 2), (12, 3), (13, 4), (13, 5), (13, 6), (13, 7), (12, 8),
     (11, 9)],
    [(12, 0), (13, 1), (14, 2), (15, 3), (15, 4), (15, 5), (15, 6),
     (15, 7), (15, 8), (14, 9), (13, 10), (12, 11)],
]


def dial(frame):
    """Draws the icon of a call that starts: a computer with a yellow
    screen, and frame + 1 signal arcs."""
    img = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
    computer(img, 0, 2, OLIVE, YELLOW)
    for arc in ARCS[:frame + 1]:
        for p in arc:
            img.putpixel(p, YELLOW)
    return img


# a red disc of 9 x 9 pixels with a thick white cross: R red, M maroon
# edge, W white
FAIL = [
    '..MRRRM..',
    '.MRRRRRM.',
    'MRWWRWWRM',
    'RRWWWWWRR',
    'RRRWWWRRR',
    'RRWWWWWRR',
    'MRWWRWWRM',
    '.MRRRRRM.',
    '..MRRRM..',
]


def fail():
    """Draws the icon of a call that failed (BUSY, NO CARRIER): the two
    computers with dark screens, and a red disc with a cross."""
    img = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
    cable(img)
    computer(img, 0, 0, DARK_GREEN)
    computer(img, 7, 5, DARK_GREEN)
    colours = {'R': RED, 'M': MAROON, 'W': LIGHT}
    for dy, row in enumerate(FAIL):
        for dx, ch in enumerate(row):
            if ch in colours:
                img.putpixel((7 + dx, 7 + dy), colours[ch])
    return img


def ico(path, img16):
    """Writes img16 (16 x 16) as an icon file of 16 and 32 pixels, in
    256 colours and in 32-bit colour."""
    img32 = img16.resize((32, 32), Image.NEAREST)
    entries = [(16, 8, 256, dib_8(img16)), (32, 8, 256, dib_8(img32)),
               (16, 32, 0, dib_32(img16)), (32, 32, 0, dib_32(img32))]
    head = struct.pack('<HHH', 0, 1, len(entries))
    offset = 6 + 16 * len(entries)
    dirs, data = b'', b''
    for size, bpp, colours, blob in entries:
        dirs += struct.pack('<BBBBHHII', size, size, colours % 256, 0, 1,
                            bpp, len(blob), offset)
        offset += len(blob)
        data += blob
    with open(path, 'wb') as f:
        f.write(head + dirs + data)


if __name__ == '__main__':
    for tx in (0, 1):
        for rx in (0, 1):
            ico(os.path.join(RES, f'tray-net-{tx}{rx}.ico'), net(tx, rx))
    for frame in range(3):
        ico(os.path.join(RES, f'tray-dial-{frame}.ico'), dial(frame))
    ico(os.path.join(RES, 'tray-fail.ico'), fail())
