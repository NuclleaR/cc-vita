#!/usr/bin/env python3
"""The app's own LiveArea art: hills at dusk and its name, drawn here from lines and circles.
Nothing of the game's is in it, so a VPK with it may be given to others. (make_livearea.sh makes
art from the game's, for your own console only.)

  draw_cover.py OUT    writes OUT/sce_sys/: icon0.png, livearea/contents/bg.png and startup.png

The build runs it when there is no LIVEAREA_DIR. Needs nothing but Python."""
import math
import os
import struct
import sys
import zlib

SKY = ((0, (22, 30, 66)), (.45, (74, 62, 122)), (.75, (206, 106, 104)), (1, (250, 190, 112)))
HILLS = ((52, 50, 98), (36, 40, 78), (20, 26, 52))      # far to near
INK, LIGHT, SUN = (16, 20, 44), (255, 250, 236), (255, 226, 160)


def arc(cx, cy, rx, ry, a, b, n=14):
    """from angle a to b, in degrees, clockwise from the right"""
    steps = (math.radians(a + (b - a) * i / n) for i in range(n + 1))
    return [(cx + rx * math.cos(t), cy + ry * math.sin(t)) for t in steps]


# each letter: how wide it is, and its strokes; it is 1 high
P = [(0, 1), (0, 0), (.34, 0)] + arc(.34, .28, .28, .28, -90, 90) + [(0, .56)]
LETTERS = {
    'A': (.8, [[(0, 1), (.4, 0), (.8, 1)], [(.15, .66), (.65, .66)]]),
    'C': (.74, [arc(.42, .5, .42, .5, -48, -312, 24)]),
    'F': (.58, [[(.58, 0), (0, 0), (0, 1)], [(0, .48), (.48, .48)]]),
    'I': (0, [[(0, 0), (0, 1)]]),
    'L': (.55, [[(0, 0), (0, 1), (.55, 1)]]),
    'N': (.7, [[(0, 1), (0, 0), (.7, 1), (.7, 0)]]),
    'O': (.86, [arc(.43, .5, .43, .5, 0, 360, 28)]),
    'P': (.62, [P]),
    'R': (.64, [P, [(.32, .56), (.64, 1)]]),
    'T': (.74, [[(0, 0), (.74, 0)], [(.37, 0), (.37, 1)]]),
    'U': (.7, [[(0, 0), (0, .65)] + arc(.35, .65, .35, .35, 180, 0) + [(.7, 0)]]),
    'V': (.8, [[(0, 0), (.4, 1), (.8, 0)]]),
    ' ': (.3, []),
}


def text_width(text, size, gap):
    return sum(LETTERS[c][0] * size + gap for c in text) - gap


class Picture:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.rows = [[(0, 0, 0)] * w for _ in range(h)]

    def mix(self, x, y, colour, part):
        if part > 0:
            part = min(part, 1)
            self.rows[y][x] = tuple(a + (b - a) * part for a, b in zip(self.rows[y][x], colour))

    def sky(self, horizon):
        for y in range(self.h):
            at = min(y / horizon, 1)
            for (a, ca), (b, cb) in zip(SKY, SKY[1:]):
                if at <= b:
                    f = (at - a) / (b - a)
                    self.rows[y] = [tuple(p + (q - p) * f for p, q in zip(ca, cb))] * self.w
                    break

    def disc(self, cx, cy, r, colour, strength=1):
        for y in range(max(0, int(cy - r - 1)), min(self.h, int(cy + r + 1) + 1)):
            for x in range(max(0, int(cx - r - 1)), min(self.w, int(cx + r + 1) + 1)):
                self.mix(x, y, colour, strength * min(1, r - math.hypot(x + .5 - cx, y + .5 - cy) + .5))

    def hill(self, top, colour):
        """all below top(x)"""
        for x in range(self.w):
            edge = top(x + .5)
            for y in range(max(0, int(edge) - 1), self.h):
                self.mix(x, y, colour, y + 1 - edge)

    def text(self, text, x, y, size, width, gap, colour):
        """its strokes' middles start at (x, y)"""
        for c in text:
            wide, strokes = LETTERS[c]
            lines = [((x + a[0] * size, y + a[1] * size), (x + b[0] * size, y + b[1] * size))
                     for s in strokes for a, b in zip(s, s[1:])]
            m = width / 2 + 1
            for py in range(max(0, int(y - m)), min(self.h, int(y + size + m) + 1)):
                for px in range(max(0, int(x - m)), min(self.w, int(x + wide * size + m) + 1)) if lines else ():
                    far = min(distance(px + .5, py + .5, a, b) for a, b in lines)
                    self.mix(px, py, colour, width / 2 - far + .5)
            x += wide * size + gap

    def label(self, text, x, y, size, width, gap, edge):
        """light, with a dark edge"""
        self.text(text, x, y, size, width + 2 * edge, gap, INK)
        self.text(text, x, y, size, width, gap, LIGHT)

    def save(self, path):
        """8-bit indexed: other kinds stop the install"""
        rows = [[tuple(min(255, max(0, round(v))) for v in p) for p in row] for row in self.rows]
        count = {}
        for row in rows:
            for p in row:
                count[p] = count.get(p, 0) + 1
        colours, of = palette(count)
        raw = b''.join(b'\0' + bytes(of[p] for p in row) for row in rows)
        chunk = lambda kind, d: struct.pack('>I', len(d)) + kind + d + struct.pack('>I', zlib.crc32(kind + d))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', self.w, self.h, 8, 3, 0, 0, 0)) +
                    chunk(b'PLTE', b''.join(map(bytes, colours))) + chunk(b'IDAT', zlib.compress(raw, 9)) +
                    chunk(b'IEND', b''))


def distance(x, y, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    t = ((x - a[0]) * dx + (y - a[1]) * dy) / ((dx * dx + dy * dy) or 1)
    t = min(1, max(0, t))
    return math.hypot(x - a[0] - t * dx, y - a[1] - t * dy)


def palette(count, most=256):
    """count: how many points have each colour. At most 256 of them, and the number for each:
    the box of colours with the widest side is cut in two at its middle point, again and again."""
    def side(box):
        return max((max(p[c] for p in box) - min(p[c] for p in box), c) for c in range(3))
    boxes = [(side(list(count)), sorted(count))]
    while len(boxes) < most:
        i = max(range(len(boxes)), key=lambda n: boxes[n][0][0])
        (wide, c), box = boxes[i]
        if not wide:
            break
        box.sort(key=lambda p: (p[c], p))
        half, seen, cut = sum(count[p] for p in box) / 2, 0, 1
        for cut, p in enumerate(box[:-1], 1):
            seen += count[p]
            if seen >= half:
                break
        boxes[i:i + 1] = [(side(b), b) for b in (box[:cut], box[cut:])]
    colours, of = [], {}
    for n, (_, box) in enumerate(boxes):
        total = sum(count[p] for p in box)
        colours.append(tuple(round(sum(p[c] * count[p] for p in box) / total) for c in range(3)))
        for p in box:
            of[p] = n
    return colours, of


def scene(w, h, horizon, scale, sun):
    pic = Picture(w, h)
    pic.sky(horizon)
    pic.disc(*sun, 66 * scale, SUN, .22)   # (a wide glow takes the palette's colours from the sky)
    pic.disc(*sun, 46 * scale, LIGHT)
    for i, colour in enumerate(HILLS):
        base, high = horizon + (i * 52 - 34) * scale, (30 - i * 4) * scale
        pic.hill(lambda x: base + high * (math.sin(x / (97 * scale) + i * 2.1) + .5 * math.sin(x / (41 * scale) + i)),
                 colour)
    return pic


def main(out):
    contents = os.path.join(out, 'sce_sys', 'livearea', 'contents')

    # the gate covers the middle, x 272-568, y 131-305
    bg = scene(840, 500, 350, 1, (668, 268))
    for i in range(1, 47):   # stars, the same each time: steps that never fall in line
        x, y = int(i * .7549 % 1 * 840), int(i * .5698 % 1 * 170)
        bg.disc(x + .5, y + .5, .6 + i % 3 * .35, LIGHT, .8 - y / 260)
    bg.label('CC VITA', 34, 424, 40, 8, 13, 3)
    small = 'UNOFFICIAL PORT'
    bg.label(small, 840 - 30 - text_width(small, 15, 6), 446, 15, 2.6, 6, 2)
    bg.save(os.path.join(contents, 'bg.png'))

    # the system draws Start at x 70-210, y 117-150: the near hill is there, all of one colour
    gate = scene(280, 158, 84, .42, (226, 52))
    gate.label('CC VITA', (280 - text_width('CC VITA', 42, 12)) / 2, 25, 42, 9, 12, 3)
    gate.label(small, (280 - text_width(small, 11, 4.5)) / 2, 84, 11, 2, 4.5, 2)
    gate.save(os.path.join(contents, 'startup.png'))

    icon = scene(128, 128, 92, .36, (98, 40))
    icon.label('CC', (128 - text_width('CC', 46, 15)) / 2, 41, 46, 11, 15, 3.5)
    icon.save(os.path.join(out, 'sce_sys', 'icon0.png'))


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
