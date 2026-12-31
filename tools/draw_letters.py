"""Letters of our own for the game's font, drawn with a pen the way its Latin ones are.

    draw_letters.py data/font/uk.txt letters.bin

The build makes letters.bin for the VPK (CMakeLists.txt) and src/hostfont.c adds it to the font of
the player's own copy. What the letters look like is in data/font/uk.txt:

    А = A               the game's own A, as it is
    И = N mirrored      the game's N, the other way round
    Б 33                ours: the pen goes 33 pixels on, and the lines under it are its strokes
      6,11,6 5,28,5 6,44,6
    б = Б small         ours, made smaller: small letters of this font are low big ones

A stroke is a curve through its points. A point is x,y,width: x from where the pen starts,
y from the top of the line (the letters stand on 47, big ones begin at about 9), and how
wide the pen is there. With one point it is a dot. A # begins a comment, so a letter # cannot be drawn.
"""

import math
import struct
import sys
from dataclasses import dataclass, field
from pathlib import Path

BASELINE = 47
# What the game's small letters are next to its big ones: narrower, much lower, a little thinner.
SMALL = (0.88, 0.77, 0.85)

FINE = 4  # so many dots in a pixel, along each side
STEP = 1.5  # pixels of a curve that are drawn as a straight piece
SOFT = 3  # dots: how far the ink runs, which rounds the corners
THINNEST = 2.5  # pixels: a thinner pen could dry up in a small letter


class Failed(Exception):
    pass


Point = tuple[float, float, float]


@dataclass
class Letter:
    base: str | None = None  # a letter of the game's font
    mirrored: bool = False
    advance: float | None = None  # None: as far as the base goes
    strokes: list[list[Point]] = field(default_factory=list)


@dataclass
class Picture:
    """A letter's pixels, four bytes each, and where they are: `left` from the pen, `top` from the line's top."""

    left: int
    top: int
    width: int
    height: int
    advance: int
    rows: list[bytes]


def read(path: Path) -> dict[str, Letter]:
    letters: dict[str, Letter] = {}
    began = {}
    drawn = None  # the letter whose strokes come next
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        words = line.partition("#")[0].split()
        if not words:
            if line and not line[0].isspace():
                drawn = None  # (A letter that is commented out does not give its strokes to the one above.)
            continue
        try:
            if line[0].isspace():
                stroke = [tuple(finite(n) for n in word.split(",")) for word in words]
                if any(len(point) != 3 for point in stroke):
                    raise ValueError("a point is x,y,width")
                if any(width < THINNEST for _, _, width in stroke):
                    raise ValueError(f"a pen thinner than {THINNEST} may leave no ink")
                if drawn is None:
                    raise ValueError("a stroke of no letter")
                letters[drawn].strokes.append(stroke)
                continue
            letter, *rest = words
            drawn = letter
            if len(letter) != 1 or letter in letters:
                raise ValueError(f"{letter} is not one new letter")
            match rest:
                case ["=", base]:
                    letters[letter] = Letter(base)
                case ["=", base, "mirrored"]:
                    letters[letter] = Letter(base, mirrored=True)
                case ["=", big, "small"]:
                    letters[letter] = smaller(letters[big])
                case [advance]:
                    letters[letter] = Letter(advance=finite(advance))
                case _:
                    raise ValueError("not a letter's first line")
            began[letter] = number
        except (ValueError, KeyError) as error:
            raise Failed(f"{path}, line {number}: {line.strip()}: {error}") from error
    for letter, made in letters.items():
        if not made.base and not made.strokes:
            raise Failed(f"{path}, line {began[letter]}: {letter} has no strokes")
    return letters


def finite(text: str) -> float:
    number = float(text)
    if not math.isfinite(number):
        raise ValueError(f"{text} is not a number")
    return number


def smaller(big: Letter) -> Letter:
    if big.base or not big.strokes:
        raise ValueError("only a letter that is all ours can be made small")
    across, down, pen = SMALL
    return Letter(advance=big.advance * across,
                  strokes=[[(x * across, BASELINE + (y - BASELINE) * down, w * pen) for x, y, w in stroke]
                           for stroke in big.strokes])


def curve(points: list[Point]) -> list[Point]:
    """More points between these, on a smooth line through them all (Catmull-Rom, centripetal: it makes no loops)."""
    if len(points) < 3:
        return points
    first = tuple(2 * a - b for a, b in zip(points[0], points[1]))
    last = tuple(2 * a - b for a, b in zip(points[-1], points[-2]))
    around = [first, *points, last]
    out = [points[0]]
    for p0, p1, p2, p3 in zip(around, around[1:], around[2:], around[3:]):
        t1 = max(math.dist(p0[:2], p1[:2]), 0.01) ** 0.5
        t2 = t1 + max(math.dist(p1[:2], p2[:2]), 0.01) ** 0.5
        t3 = t2 + max(math.dist(p2[:2], p3[:2]), 0.01) ** 0.5
        pieces = max(1, math.ceil(math.dist(p1[:2], p2[:2]) / STEP))
        for piece in range(1, pieces + 1):
            t = t1 + (t2 - t1) * piece / pieces

            def between(a, b, ta, tb):
                return tuple((u * (tb - t) + v * (t - ta)) / (tb - ta) for u, v in zip(a, b))

            a1, a2, a3 = between(p0, p1, 0, t1), between(p1, p2, t1, t2), between(p2, p3, t2, t3)
            b1, b2 = between(a1, a2, 0, t2), between(a2, a3, t1, t3)
            x, y, _ = between(b1, b2, t1, t2)
            # (The pen's width goes straight from one point to the next: a curve could make it nothing.)
            out.append((x, y, p1[2] + (p2[2] - p1[2]) * piece / pieces))
    return out


def shapes(stroke: list[Point]) -> list[list[tuple[float, float]]]:
    """A stroke as convex polygons: a piece between every two points, and a round joint where they meet."""
    stroke = stroke[:1] + [point for before, point in zip(stroke, stroke[1:]) if point[:2] != before[:2]]
    if len(stroke) == 1:
        x, y, w = stroke[0]
        return [circle(x, y, w / 2)]
    line = curve(stroke)
    found = []
    for (x0, y0, w0), (x1, y1, w1) in zip(line, line[1:]):
        length = math.dist((x0, y0), (x1, y1))
        nx, ny = (y0 - y1) / length / 2, (x1 - x0) / length / 2
        found.append([(x0 + nx * w0, y0 + ny * w0), (x1 + nx * w1, y1 + ny * w1),
                      (x1 - nx * w1, y1 - ny * w1), (x0 - nx * w0, y0 - ny * w0)])
    return found + [circle(x, y, w / 2) for x, y, w in line[1:-1]]


def circle(x: float, y: float, radius: float) -> list[tuple[float, float]]:
    return [(x + radius * math.cos(a * math.pi / 12), y + radius * math.sin(a * math.pi / 12)) for a in range(24)]


def soften(rows: list[list[int]]) -> list[list[int]]:
    """Each number becomes the sum of those around it, SOFT to each side, along the rows."""
    out = []
    for row in rows:
        total, sums = 0, [0]
        for value in [0] * SOFT + row + [0] * SOFT:
            total += value
            sums.append(total)
        out.append([sums[i + 2 * SOFT + 1] - sums[i] for i in range(len(row))])
    return out


def turn(rows: list[list[int]]) -> list[list[int]]:
    return [list(column) for column in zip(*rows)]


def draw(strokes: list[list[Point]], advance: float) -> Picture:
    polygons = [shape for stroke in strokes for shape in shapes(stroke)]
    xs, ys = [x for p in polygons for x, _ in p], [y for p in polygons for _, y in p]
    left, top = math.floor(min(xs)) - 2, math.floor(min(ys)) - 2
    width, height = math.ceil(max(xs)) + 2 - left, math.ceil(max(ys)) + 2 - top

    dots = [[0] * (width * FINE) for _ in range(height * FINE)]
    for polygon in polygons:
        corners = [((x - left) * FINE, (y - top) * FINE) for x, y in polygon]
        for row in range(math.floor(min(y for _, y in corners)), math.ceil(max(y for _, y in corners)) + 1):
            crossed = [xa + (xb - xa) * (row + 0.5 - ya) / (yb - ya)
                       for (xa, ya), (xb, yb) in zip(corners, corners[1:] + corners[:1])
                       if (ya <= row + 0.5) != (yb <= row + 0.5)]
            if crossed:
                start, end = round(min(crossed)), round(max(crossed))
                dots[row][start:end] = [1] * (end - start)

    # The ink runs a little, and dries where at least half of what is around is wet.
    for _ in range(2):
        dots = turn(soften(turn(soften(dots))))
    half = (2 * SOFT + 1) ** 4 / 2
    rows = []
    for y in range(0, height * FINE, FINE):
        lines = dots[y:y + FINE]
        dark = [sum(dot > half for line in lines for dot in line[x:x + FINE]) for x in range(0, width * FINE, FINE)]
        rows.append(b"".join(bytes([n * 255 // FINE ** 2]) * 4 for n in dark))
    return trimmed(Picture(left, top, width, height, round(advance), rows))


def trimmed(picture: Picture) -> Picture:
    """Without the empty pixels around, except for one on each side."""
    rows = [y for y, row in enumerate(picture.rows) if any(row)]
    columns = [x for x in range(picture.width) if any(any(row[x * 4:x * 4 + 4]) for row in picture.rows)]
    if not rows:
        raise Failed("a letter without ink")
    top, bottom, left, right = rows[0] - 1, rows[-1] + 2, columns[0] - 1, columns[-1] + 2
    return Picture(picture.left + left, picture.top + top, right - left, bottom - top, picture.advance,
                   [row[left * 4:right * 4] for row in picture.rows[top:bottom]])


def pack(letters: dict[str, Letter]) -> bytes:
    """The file src/hostfont.c reads: how many letters there are, what each is, then the drawn ones' ink.

    A letter of the game's is only named (the app takes it from the player's own font): no pixel of
    the game's is in here.
    """
    table, ink = [], []
    for name, letter in letters.items():
        if letter.base is None:
            p = draw(letter.strokes, letter.advance)
            table.append(struct.pack("<2I3h3H", ord(name), 0, p.left, p.top, p.advance, p.width, p.height, 0))
            ink += [row[::4] for row in p.rows]
        elif letter.strokes:
            raise Failed(f"{name}: strokes over a letter of the game's font are not packed, draw all of it")
        else:
            table.append(struct.pack("<2I3h3H", ord(name), ord(letter.base), 0, 0, round(letter.advance or 0), 0, 0,
                                     letter.mirrored))
    return b"CCL1" + struct.pack("<I", len(table)) + b"".join(table + ink)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: draw_letters.py data/font/uk.txt letters.bin")
    try:
        Path(sys.argv[2]).write_bytes(pack(read(Path(sys.argv[1]))))
    except Failed as why:
        sys.exit(f"{sys.argv[1]}: {why}")
