#!/usr/bin/env python3
"""LiveArea art from renders of the user's own game files (nothing here is committed or shipped):
  make_livearea.py RENDERS FONTS OUT VERSION [BACKGROUND]
RENDERS holds scene.png (MENU.swf's title scene without logo or news bar, 1920x1088), match.png
(MENU_VIGNETTES.swf's beach ball match, the same size: used when MENU.swf has no painted scene, as
in the 2026 build), logo.png (the logo, transparent) and behemoth.png (LEGAL.swf's bird,
transparent), as make_livearea.sh renders them. FONTS holds the game's synjUnicode_20 font.
Writes OUT/sce_sys/:
  icon0.png                      128x128, the Orange Knight (the Red one from match.png)
  livearea/contents/bg.png       840x500, the scene + version (bottom left) + The Behemoth (bottom right)
  livearea/contents/startup.png  280x158, the logo on the picture of the system's gate (template.xml):
                                 the Vita draws the frame and the Start button itself, bottom middle
BACKGROUND: a picture of your own to use in place of the scene (scaled to 500 high, centre cropped).
The gate covers the background's middle, x 272-568, y 131-305. Every PNG is 8-bit indexed as the
Vita wants. tests/livearea_test.py checks the result."""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bmfont
from PIL import Image, ImageDraw, ImageFilter

src, fonts, out, version = sys.argv[1:5]
own_bg = sys.argv[5] if len(sys.argv) > 5 and sys.argv[5] else None

def outline(im, r, col=(0, 0, 0)):
    a = im.split()[3].filter(ImageFilter.MaxFilter(2 * r + 1))
    o = Image.new('RGBA', im.size, col + (255,))
    o.putalpha(a)
    o.alpha_composite(im)
    return o

def pad(im, r):
    p = Image.new('RGBA', (im.width + 2 * r, im.height + 2 * r))
    p.alpha_composite(im, (r, r))
    return p

def indexed(img, path):
    img.convert('RGB').quantize(256).save(path, optimize=True)

def trimmed(path):
    im = Image.open(path).convert('RGBA')
    return im.crop(im.getbbox())

scene = Image.open(os.path.join(src, 'scene.png')).convert('RGBA')
logo, beh = trimmed(os.path.join(src, 'logo.png')), trimmed(os.path.join(src, 'behemoth.png'))

painted = max(hi - lo for lo, hi in scene.crop((960, 544, 1920, 1088)).convert('RGB').getextrema()) > 0
if painted:
    # the scene scaled to 500 high, cropped from the left so the knights stay in
    s = 500 / scene.height
    bg = scene.resize((round(scene.width * s), 500), Image.LANCZOS)
    bg = bg.crop((bg.width - 840, 0, bg.width, 500))
    icon = (1405, 562, 1705, 862)   # the Orange Knight's head
else:
    # the match, closer: the crying Red Knight left of the gate, the Blue Knight right of it
    scene = Image.open(os.path.join(src, 'match.png')).convert('RGBA')
    bg = scene.resize((840, 500), Image.LANCZOS, box=(497, 394, 1664, 1088))
    icon = (658, 604, 884, 830)   # the Red Knight's head
if own_bg:
    o = Image.open(own_bg).convert('RGBA')
    o = o.resize((max(840, round(o.width * 500 / o.height)), 500), Image.LANCZOS)
    bg = o.crop(((o.width - 840) // 2, 0, (o.width - 840) // 2 + 840, 500))
font = bmfont.load(os.path.join(fonts, 'synjUnicode_20.fnt'), os.path.join(fonts, 'synjUnicode_20_0.dds'))
lab = bmfont.text(font, version)
lab = outline(pad(lab.resize((round(lab.width * 26 / lab.height), 26), Image.LANCZOS), 4), 3)
bg.alpha_composite(lab, (20, 480 - lab.height))
b = beh.resize((round(beh.width * 70 / beh.height), 70), Image.LANCZOS)
b = outline(pad(b, 3), 2, (255, 255, 255))
bg.alpha_composite(b, (840 - 20 - b.width, 482 - b.height))

# startup.png: the logo over rays of the menu's purple. The Vita draws Start at x 70-210, y 117-150,
# so the logo stays above it. Drawn at 4x: PIL's polygons have hard edges
W, H, X = 280, 158, 4
st = Image.new('RGBA', (W * X, H * X), (84, 62, 150, 255))
d = ImageDraw.Draw(st)
cx, cy = W * X / 2, 62 * X
for i in range(0, 24, 2):
    a0, a1 = math.radians(i * 15 - 4), math.radians(i * 15 + 11)
    r = W * X
    d.polygon([(cx, cy), (cx + r * math.cos(a0), cy + r * math.sin(a0)),
               (cx + r * math.cos(a1), cy + r * math.sin(a1))], fill=(97, 74, 168, 255))
st = st.resize((W, H), Image.LANCZOS)
lg = logo.resize((244, round(logo.height * 244 / logo.width)), Image.LANCZOS)
st.alpha_composite(lg, ((W - lg.width) // 2, 62 - lg.height // 2))

contents = os.path.join(out, 'sce_sys', 'livearea', 'contents')
os.makedirs(contents, exist_ok=True)
indexed(bg, os.path.join(contents, 'bg.png'))
indexed(st, os.path.join(contents, 'startup.png'))
indexed(scene.crop(icon).resize((128, 128), Image.LANCZOS), os.path.join(out, 'sce_sys', 'icon0.png'))
print('LiveArea art written to', os.path.join(out, 'sce_sys'))
