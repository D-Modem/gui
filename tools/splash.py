#!/usr/bin/env python3
"""Makes the logo of the start-up splash from tools/splash.js's PNG:

  windows/res/splash.bmp   400x120, 24-bit, no compression (Windows 95
                           and each clang-retro MFC target read it)"""
import os

from PIL import Image

ROOT = os.path.join(os.path.dirname(__file__), '..')


def main():
    """Convert build/splash/splash.png to a 24-bit BMP in windows/res."""
    img = Image.open(os.path.join(ROOT, 'build', 'splash', 'splash.png')).convert('RGB')
    img.save(os.path.join(ROOT, 'windows', 'res', 'splash.bmp'), 'BMP')


if __name__ == '__main__':
    main()
