#!/usr/bin/env python3
"""The app's own LiveArea art (tools/livearea/draw_cover.py): the Vita takes it, it is the same each
time, and there is something to see on it. Needs nothing but Python."""
import os
import struct
import subprocess
import sys
import tempfile
import zlib

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CONTENTS = 'sce_sys/livearea/contents/'
SIZES = {'sce_sys/icon0.png': (128, 128), CONTENTS + 'bg.png': (840, 500), CONTENTS + 'startup.png': (280, 158)}
BUTTON = (70, 117, 210, 158)   # where the system draws Start on the gate's picture (measured on a Vita)
GATE = (272, 131, 568, 305)    # what the gate covers of the background
failed = 0


def check(ok, what):
    global failed
    print(('ok    ' if ok else 'FAIL  ') + what)
    failed += not ok


def draw(*outs):
    """into each folder, side by side"""
    runs = [subprocess.Popen([sys.executable, os.path.join(REPO, 'tools/livearea/draw_cover.py'), o]) for o in outs]
    if any([r.wait() for r in runs]):
        return [None] * len(outs)
    return [{name: open(os.path.join(o, name), 'rb').read() for name in SIZES} for o in outs]


def points(data, size):
    """The picture's points as rows of (r, g, b)"""
    at, parts = 8, {}
    while at < len(data):
        n, kind = struct.unpack_from('>I4s', data, at)
        parts[kind] = parts.get(kind, b'') + data[at + 8:at + 8 + n]
        at += 12 + n
    raw, colours = zlib.decompress(parts[b'IDAT']), parts[b'PLTE']
    w, h = size
    rows = []
    for y in range(h):
        row = raw[y * (w + 1):(y + 1) * (w + 1)]
        assert row[0] == 0   # no filter
        rows.append([tuple(colours[i * 3:i * 3 + 3]) for i in row[1:]])
    return rows


def part(rows, box):
    x0, y0, x1, y1 = box
    return [p for row in rows[y0:y1] for p in row[x0:x1]]


with tempfile.TemporaryDirectory() as a, tempfile.TemporaryDirectory() as b:
    art, again = draw(a, b)
check(art is not None, 'the art is drawn')
if art:
    check(art == again, 'the same each time')
    pics = {}
    for name, size in SIZES.items():
        data = art[name]
        # bit depth, colour type and interlacing: other kinds stop the install
        ok = struct.unpack_from('>II', data, 16) == size and data[24:26] == b'\x08\x03' and data[28] == 0
        check(ok, f'{name} is {size[0]}x{size[1]}, 8-bit indexed')
        pics[name] = points(data, size)
    icon, bg, gate = pics.values()
    light = lambda ps: sum(min(p) > 200 for p in ps) / len(ps)
    check(len(set(part(icon, (0, 0, 128, 128)))) > 30 and light(part(icon, (16, 32, 112, 96))) > .1,
          'the icon has a picture and letters')
    for side, box in (('left', (0, 0, GATE[0], 500)), ('right', (GATE[2], 0, 840, 500))):
        check(len(set(part(bg, box))) > 60, f'the background has a picture on the {side} of the gate')
    check(light(part(gate, (20, 10, 260, 90))) > .1, 'the name is on the gate\'s picture')
    under = part(gate, BUTTON)
    spread = max(max(c) - min(c) for c in zip(*under))
    check(spread < 60, f'nothing is drawn under the Start button (spread {spread})')

print('all passed' if not failed else f'{failed} failed')
sys.exit(failed > 0)
