#!/usr/bin/env python3
"""Makes the logo of the start-up splash from tools/splash.js's PNGs:

  windows/res/splash-k.bmp   the logo on black
  windows/res/splash-w.bmp   the logo on white

Each is 400x120, 24-bit, with no compression (Windows 95 and each
clang-retro MFC target read it).  The app mixes the two with the button
face colour of the user's scheme (windows/src/splash.cpp)."""
import os

from PIL import Image

ROOT = os.path.join(os.path.dirname(__file__), '..')


def main():
    """Convert build/splash/k.png and w.png to 24-bit BMPs in windows/res."""
    for name in ('k', 'w'):
        img = Image.open(os.path.join(ROOT, 'build', 'splash', f'{name}.png')).convert('RGB')
        img.save(os.path.join(ROOT, 'windows', 'res', f'splash-{name}.bmp'), 'BMP')


if __name__ == '__main__':
    main()
