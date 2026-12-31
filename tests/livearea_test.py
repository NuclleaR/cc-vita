#!/usr/bin/env python3
"""The LiveArea page: it starts the game from the system's own gate (the framed picture with the
blue Start button), and the art made for it is what the Vita takes.

  livearea_test.py [ART]    ART: a folder made by tools/livearea/make_livearea.sh, or a .vpk built
                            with it (needs Pillow); without it only template.xml is looked at"""
import io
import os
import re
import sys
import xml.etree.ElementTree as ET
import zipfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CONTENTS = 'sce_sys/livearea/contents/'
SIZES = {'sce_sys/icon0.png': (128, 128), CONTENTS + 'bg.png': (840, 500), CONTENTS + 'startup.png': (280, 158)}
BUTTON = (70, 117, 210, 158)   # where the system draws Start on the gate's picture (measured on a Vita)
failed = 0


def check(ok, what):
    global failed
    print(('ok   ' if ok else 'FAIL ') + what)
    failed += not ok


def template(text):
    page = ET.fromstring(text)
    gate = page.findtext('gate/startup-image', '').strip()
    check(gate == 'startup.png', 'the system\'s gate starts the game, with startup.png in it')
    targets = [t.text for t in page.iter('target')]
    check(not any('psla:eboot' in (t or '') for t in targets), 'no picture of our own stands in for the Start button')
    check(page.get('style') == 'a1', 'the gate is in the middle (style a1)')
    return [i.text.strip() for i in page.iter() if i.tag in ('image', 'startup-image')]


def colours(im):
    return len(im.convert('RGB').getcolors(1 << 24))


def art(read):
    from PIL import Image
    pics = {}
    for name, size in SIZES.items():
        try:
            data = read(name)
        except (KeyError, FileNotFoundError):
            check(False, f'{name} is there')
            continue
        pics[name] = im = Image.open(io.BytesIO(data))
        # bit depth, colour type and interlacing, from the PNG's header: other kinds stop the install
        check(im.size == size and data[24:26] == b'\x08\x03' and data[28] == 0,
              f'{name} is {size[0]}x{size[1]}, 8-bit indexed (it is {im.size[0]}x{im.size[1]}, {im.mode})')
    if len(pics) < len(SIZES):
        return
    icon, bg, startup = (pics[n] for n in SIZES)
    w, h = bg.size
    for part, box in (('left', (0, 0, w // 3, h)), ('right', (w * 2 // 3, 0, w, h))):
        check(colours(bg.crop(box)) > 60, f'the background has a picture on the {part} of the gate')
    check(colours(icon) > 30, 'the icon has a picture')
    if startup.size == SIZES[CONTENTS + 'startup.png']:
        rgb = startup.convert('RGB')
        logo = [p for _, p in rgb.crop((0, 0, 280, BUTTON[1])).getcolors(1 << 24)]
        near = lambda c: any(sum(abs(a - b) for a, b in zip(p, c)) < 60 for p in logo)
        check(all(map(near, ((102, 204, 102), (255, 0, 0), (102, 153, 255), (255, 153, 0)))),
              'the logo is on the gate\'s picture, in its four colours')
        spread = max(hi - lo for lo, hi in rgb.crop(BUTTON).getextrema())
        check(spread < 60, f'nothing is drawn under the Start button (spread {spread})')


names = template(open(os.path.join(REPO, CONTENTS, 'template.xml'), encoding='utf-8').read())
cmake = open(os.path.join(REPO, 'CMakeLists.txt'), encoding='utf-8').read()
packed = set(re.findall(re.escape(CONTENTS) + r'(\S+?)\)?\s*$', cmake, re.M))
check(set(names) <= packed, f'the package gets every picture the page names ({", ".join(names)})')

if len(sys.argv) > 1:
    if os.path.isdir(sys.argv[1]):
        art(lambda name: open(os.path.join(sys.argv[1], name), 'rb').read())
    else:
        with zipfile.ZipFile(sys.argv[1]) as z:
            template(z.read(CONTENTS + 'template.xml') if CONTENTS + 'template.xml' in z.namelist() else '<none/>')
            art(z.read)
sys.exit(failed > 0)
