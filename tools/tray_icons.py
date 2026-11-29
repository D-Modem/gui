#!/usr/bin/env python3
"""Makes the icons of the notification area (the tray), as pixel art of
CRT monitors:

  windows/res/tray-net-TR.ico  a call is connected: two monitors, the
                               back one lights when data goes out (T=1)
                               and the front one lights when data comes
                               in (R=1)
  windows/res/tray-dial-N.ico  a call starts (dialling, ringing,
                               answering): a monitor with signal arcs,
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

INK = (0, 0, 0, 255)
FACE = (192, 192, 192, 255)
LIGHT = (255, 255, 255, 255)
SHADE = (128, 128, 128, 255)
SCREEN_OFF = (0, 64, 64, 255)
SCREEN_ON = (0, 255, 0, 255)
GLARE_ON = (192, 255, 192, 255)
AMBER = (255, 192, 0, 255)
GLARE_AMBER = (255, 240, 160, 255)


def rect(img, x0, y0, x1, y1, c):
    """Fills the rectangle from (x0, y0) to (x1, y1), inclusive."""
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            img.putpixel((x, y), c)


# A CRT monitor of 10 x 11 pixels, seen from the front and a little from
# the side: the deep case of the tube goes back at the top and the right.
# K ink, L light edge, F face, S shade, D case, C screen, . clear.
CRT = [
    '..KKKKKK..',
    '.KDDDDDDK.',
    'KKKKKKKKDK',
    'KLLLLLLSDK',
    'KLFCCCFSDK',
    'KLCCCCCSDK',
    'KLCCCCCSDK',
    'KLFCCCFSK.',
    'KKKKKKKKK.',
    '..KSSSK...',
    '.KKKKKKK..',
]
CASE = (160, 160, 160, 255)


def computer(img, x, y, screen, glare=None):
    """Draws a CRT monitor (CRT) with its top left corner at (x, y). The
    screen has the colour screen, and a glare pixel at its top left
    when glare is set. The corners of the screen are rounded."""
    colours = {'K': INK, 'L': LIGHT, 'F': FACE, 'S': SHADE, 'D': CASE,
               'C': screen}
    for dy, row in enumerate(CRT):
        for dx, ch in enumerate(row):
            if ch in colours:
                img.putpixel((x + dx, y + dy), colours[ch])
    if glare:
        img.putpixel((x + 3, y + 5), glare)


def net(tx, rx):
    """Draws the icon of a connected call: the back computer lit for
    data out (tx), the front computer lit for data in (rx)."""
    img = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
    computer(img, 0, 0, SCREEN_ON if tx else SCREEN_OFF,
             GLARE_ON if tx else None)
    computer(img, 6, 5, SCREEN_ON if rx else SCREEN_OFF,
             GLARE_ON if rx else None)
    return img


# the pixels of the three signal arcs, from the nearest
ARCS = [
    [(11, 6), (12, 7), (12, 8), (11, 9)],
    [(12, 4), (13, 5), (14, 6), (14, 7), (14, 8), (14, 9), (13, 10),
     (12, 11)],
    [(13, 2), (14, 3), (15, 4), (15, 5), (15, 6), (15, 7), (15, 8),
     (15, 9), (15, 10), (15, 11), (14, 12), (13, 13)],
]


def dial(frame):
    """Draws the icon of a call that starts: a computer with an amber
    screen, and frame + 1 signal arcs."""
    img = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
    computer(img, 0, 2, AMBER, GLARE_AMBER)
    for arc in ARCS[:frame + 1]:
        for p in arc:
            img.putpixel(p, AMBER)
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
