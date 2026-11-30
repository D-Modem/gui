# The settings of dmgbuild (https://github.com/dmgbuild/dmgbuild) for the
# disk images dmodem-macos-universal.dmg and dmodem-macosx10.4.dmg
# (.github/workflows/build.yml):
#
#   dmgbuild -s winport/dmg-settings.py -D app=out/D-Modem.app \
#       -D background=dmg-background.tiff D-Modem dmodem-macos-universal.dmg
#
# dmgbuild writes the Finder's .DS_Store itself: it needs no Finder and no
# AppleScript. The window shows D-Modem.app and a link to Applications on
# the background (assets/dmg-background.svg, 640 x 400 points). The
# macOS background is a TIFF with the 1x and the 2x (Retina) images in
# it (tiffutil -cathidpicheck). The Mac OS X 10.4 background is the 1x
# PNG only (dmg-background-legacy.png). The file system is HFS+, with zlib
# compression (UDZO): Mac OS X 10.4 reads these.
import os.path

# `defines` comes from dmgbuild (the -D options).
app = defines['app']  # noqa: F821
background = defines['background']  # noqa: F821

format = 'UDZO'
filesystem = 'HFS+'
files = [app]
symlinks = {'Applications': '/Applications'}
badge_icon = None
icon_locations = {
    os.path.basename(app): (170, 200),
    'Applications': (470, 200),
}

# The window: the size of the background, with no toolbar, sidebar,
# path bar or status bar
window_rect = ((200, 120), (640, 400))
show_status_bar = False
show_tab_view = False
show_toolbar = False
show_pathbar = False
show_sidebar = False
default_view = 'icon-view'
show_icon_preview = False
arrange_by = None
icon_size = 128
text_size = 13
