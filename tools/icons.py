#!/usr/bin/env python3
"""Makes the app's icon files from tools/icons.js's PNGs (build/icons):

  windows/res/dmodem.ico          16, 32 and 48 in 256 colours (Windows 9x)
                                  and in 32-bit colour with alpha (XP on),
                                  256 as PNG
  winport/data/dmodem.icns        the icon of the macOS app bundle: 16 to
                                  1024, as PNG and in the old RGB types
  winport/data/dmodem-legacy.icns the icon of the Mac OS X 10.4 app
                                  bundle: 16, 32, 48 and 128 in the old
                                  RGB types only (10.4 reads no PNG)

The .ico is written by hand: Windows 95 reads only BMP entries. The
.icns too: Pillow writes PNG entries only."""
import io
import os
import struct

from PIL import Image

ROOT = os.path.join(os.path.dirname(__file__), '..')
SRC = os.path.join(ROOT, 'build', 'icons')


def png(size):
    return Image.open(os.path.join(SRC, f'{size}.png')).convert('RGBA')


def and_mask(img):
    w, h = img.size
    stride = ((w + 31) // 32) * 4
    rows = []
    for y in range(h - 1, -1, -1):
        bits = bytearray(stride)
        for x in range(w):
            if img.getpixel((x, y))[3] < 128:
                bits[x // 8] |= 0x80 >> (x % 8)
        rows.append(bytes(bits))
    return b''.join(rows)


def dib_32(img):
    w, h = img.size
    header = struct.pack('<IiiHHIIiiII', 40, w, h * 2, 1, 32, 0, 0, 0, 0, 0, 0)
    px = bytearray()
    for y in range(h - 1, -1, -1):
        for x in range(w):
            r, g, b, a = img.getpixel((x, y))
            px += bytes((b, g, r, a))
    return header + bytes(px) + and_mask(img)


def dib_8(img):
    w, h = img.size
    # 255 colours of the opaque pixels, on black where it is clear
    flat = Image.new('RGB', img.size, (0, 0, 0))
    flat.paste(img, mask=img.split()[3])
    q = flat.quantize(colors=256, method=Image.Quantize.MEDIANCUT)
    pal = q.getpalette()[:256 * 3]
    pal += [0] * (256 * 3 - len(pal))
    header = struct.pack('<IiiHHIIiiII', 40, w, h * 2, 1, 8, 0, 0, 0, 0, 256, 0)
    table = bytearray()
    for i in range(256):
        r, g, b = pal[i * 3:i * 3 + 3]
        table += bytes((b, g, r, 0))
    stride = (w + 3) & ~3
    px = bytearray()
    for y in range(h - 1, -1, -1):
        row = bytes(q.getpixel((x, y)) for x in range(w))
        px += row + bytes(stride - w)
    return header + bytes(table) + bytes(px) + and_mask(img)


def ico(path):
    entries = []
    for size in (16, 32, 48):
        img = png(size)
        entries.append((size, 8, 256, dib_8(img)))
    for size in (16, 32, 48):
        entries.append((size, 32, 0, dib_32(png(size))))
    b = io.BytesIO()
    png(256).save(b, 'PNG')
    entries.append((256, 32, 0, b.getvalue()))
    head = struct.pack('<HHH', 0, 1, len(entries))
    offset = 6 + 16 * len(entries)
    dirs, data = b'', b''
    for size, bpp, colours, blob in entries:
        dirs += struct.pack('<BBBBHHII', size % 256, size % 256,
                            colours % 256, 0, 1, bpp, len(blob), offset)
        offset += len(blob)
        data += blob
    with open(path, 'wb') as f:
        f.write(head + dirs + data)


# The old RGB types of .icns (Mac OS 8.5 and later): the image as 24-bit
# RGB, each channel compressed alone, and an 8-bit mask
ICNS_RGB = {16: (b'is32', b's8mk'), 32: (b'il32', b'l8mk'),
            48: (b'ih32', b'h8mk'), 128: (b'it32', b't8mk')}
# The PNG types (Mac OS X 10.5 and later): 128, 256, 512, then the
# Retina sizes (32, 64, 256, 512 and 1024 for 16 to 512 at 2x)
ICNS_PNG = ((b'ic07', 128), (b'ic08', 256),
            (b'ic09', 512), (b'ic11', 32), (b'ic12', 64), (b'ic13', 256),
            (b'ic14', 512), (b'ic10', 1024))


def icns_rle(data):
    """Compresses one channel as the old .icns types do: a byte n < 0x80
    gives n + 1 literal bytes, a byte n >= 0x80 gives the next byte
    n - 0x80 + 3 times."""
    out = bytearray()
    i, n = 0, len(data)
    while i < n:
        run = 1
        while i + run < n and run < 130 and data[i + run] == data[i]:
            run += 1
        if run >= 3:
            out += bytes((0x80 + run - 3, data[i]))
            i += run
            continue
        start = i
        while i < n and i - start < 128:
            if i + 2 < n and data[i] == data[i + 1] == data[i + 2]:
                break
            i += 1
        out += bytes((i - start - 1,)) + data[start:i]
    return bytes(out)


def icns_rgb(size):
    """Gives the old RGB entry and the mask entry of this size."""
    img = png(size)
    rgb = b''.join(icns_rle(bytes(img.getchannel(c).tobytes()))
                   for c in 'RGB')
    if size == 128:
        rgb = b'\0\0\0\0' + rgb
    return rgb, img.getchannel('A').tobytes()


def icns(path, legacy):
    """Writes an .icns file. With legacy, the old RGB types only."""
    entries = []
    for size, (kind, mask) in ICNS_RGB.items():
        rgb, alpha = icns_rgb(size)
        entries += [(kind, rgb), (mask, alpha)]
    if not legacy:
        for kind, size in ICNS_PNG:
            b = io.BytesIO()
            png(size).save(b, 'PNG')
            entries.append((kind, b.getvalue()))
    body = b''.join(kind + struct.pack('>I', 8 + len(blob)) + blob
                    for kind, blob in entries)
    with open(path, 'wb') as f:
        f.write(b'icns' + struct.pack('>I', 8 + len(body)) + body)


if __name__ == '__main__':
    ico(os.path.join(ROOT, 'windows', 'res', 'dmodem.ico'))
    data = os.path.join(ROOT, 'winport', 'data')
    icns(os.path.join(data, 'dmodem.icns'), legacy=False)
    icns(os.path.join(data, 'dmodem-legacy.icns'), legacy=True)
