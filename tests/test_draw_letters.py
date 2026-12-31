import struct
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import draw_letters  # noqa: E402
from draw_letters import Letter, Picture  # noqa: E402


def ink(picture: Picture) -> dict[tuple[int, int], int]:
    """How dark each pixel is, by its place in the line. All four bytes of a pixel are the same, as in the game's."""
    found = {}
    for y, row in enumerate(picture.rows):
        for x in range(picture.width):
            pixel = row[x * 4:x * 4 + 4]
            assert len(set(pixel)) == 1, pixel
            if pixel[0]:
                found[picture.left + x, picture.top + y] = pixel[0]
    return found


class Reading(unittest.TestCase):
    def read(self, text: str) -> dict:
        with tempfile.TemporaryDirectory() as folder:
            file = Path(folder) / "letters.txt"
            file.write_text(text, encoding="utf-8")
            return draw_letters.read(file)

    def test_the_kinds_of_letters(self):
        letters = self.read("# ours\n\n"
                            "\u0410 = A\n"
                            "\u0418 = N mirrored   # the other way round\n"
                            "\u0419 = N mirrored\n"
                            "  12,0,4 18.5,4,5 25,-1,4\n"
                            "\u0413 28\n"
                            "  5,11,6 4,46,5\n"
                            "  4,12,6 26,11,5\n")
        self.assertEqual(list(letters), ["\u0410", "\u0418", "\u0419", "\u0413"])
        a, y, short_y, g = letters.values()
        self.assertEqual((a.base, a.mirrored, a.advance, a.strokes), ("A", False, None, []))
        self.assertEqual((y.base, y.mirrored), ("N", True))
        self.assertEqual(short_y.strokes, [[(12, 0, 4), (18.5, 4, 5), (25, -1, 4)]])
        self.assertEqual((g.base, g.advance, len(g.strokes)), (None, 28, 2))

    def test_a_small_letter_is_a_big_one_made_smaller(self):
        big, small = self.read("\u0413 40\n  10,7,6 10,47,6\n\u0433 = \u0413 small\n").values()
        self.assertLess(small.advance, big.advance)
        (_, top, top_width), (_, bottom, _) = small.strokes[0]
        self.assertEqual(bottom, 47, "it stands on the same line")
        self.assertTrue(12 < top < 22, top)
        # (Made as thin as it is low, it would look pale next to the big one.)
        self.assertGreater(top_width / 6, (bottom - top) / 40)

    def test_a_note_between_strokes(self):
        letter, = self.read("\u0411 30\n  1,2,5\n  # the bowl\n  3,4,5\n").values()
        self.assertEqual(len(letter.strokes), 2)

    def test_the_thinnest_pen_there_may_be_leaves_ink_in_a_small_letter(self):
        thin = draw_letters.THINNEST
        big, small = self.read(f"\u0411 30\n  5,10,{thin} 5,40,{thin}\n  20,20,{thin}\n\u0431 = \u0411 small\n").values()
        for letter in (big, small):
            for stroke in letter.strokes:
                self.assertGreater(max(ink(draw_letters.draw([stroke], 30)).values()), 127)

    def test_says_where_it_does_not_understand(self):
        for text, line in (("\u0410 = A\n\u0411 thirty\n", 2), ("  1,2,3\n", 1), ("\u0411 30\n  1,2\n", 2),
                           ("\u0411 30\n", 1), ("\u0410 = A\n\u0410 = A\n", 2), ("\u0433 = \u0413 small\n", 1),
                           ("\u0411 30\n  1,2,0\n", 2), ("\u0410 = A slanted\n", 1),
                           # Strokes whose letter is commented out are not the letter's above.
                           ("\u0410 = A\n#\u0411 30\n  1,2,5\n", 3), ("\u0410 = A\n# 30\n  1,2,5\n", 3),
                           # So thin that the ink would dry up, and no numbers at all.
                           ("\u0411 30\n  1,2,1 5,2,1\n", 2), ("\u0411 30\n  nan,2,5\n", 2), ("\u0411 inf\n  1,2,5\n", 1)):
            with self.subTest(text=text), self.assertRaisesRegex(draw_letters.Failed, rf"\bline {line}\b"):
                self.read(text)


class Drawing(unittest.TestCase):
    def test_a_straight_stroke(self):
        at = ink(draw_letters.draw([[(10, 10, 6), (10, 40, 6)]], 20))
        for y in range(12, 38):
            self.assertEqual([x for x in range(0, 20) if at.get((x, y)) == 255], list(range(7, 13)), y)
            self.assertEqual([x for x in range(0, 20) if (x, y) in at], list(range(7, 13)), y)
        self.assertTrue(all(9 <= y <= 40 for _, y in at))
        # The corners of its ends are round: ink, not a ruler.
        self.assertGreater(at[9, 10], at.get((7, 10), 0))

    def test_the_picture_is_no_bigger_than_the_ink(self):
        picture = draw_letters.draw([[(10, 10, 6), (10, 40, 6)]], 20)
        self.assertEqual((picture.left, picture.top, picture.width, picture.height, picture.advance), (6, 9, 8, 32, 20))
        self.assertEqual([len(row) for row in picture.rows], [8 * 4] * 32)
        edge = [*picture.rows[0], *picture.rows[-1], *(b for r in picture.rows for b in (*r[:4], *r[-4:]))]
        self.assertFalse(any(edge), "an empty pixel around, or the GPU cuts the letter's edge")

    def test_a_pen_that_is_pressed_harder(self):
        at = ink(draw_letters.draw([[(20, 10, 4), (20, 50, 12)]], 40))
        wide = [sum(at.get((x, y), 0) for x in range(40)) / 255 for y in (15, 30, 45)]
        for got, wanted in zip(wide, (5, 8, 11), strict=True):
            self.assertAlmostEqual(got, wanted, delta=0.6)

    def test_a_curve_goes_through_its_points_and_has_no_corners(self):
        points = [(8, 40, 5), (8, 15, 5), (32, 15, 5), (32, 40, 5)]
        at = ink(draw_letters.draw([points], 40))
        for x, y, _ in points[1:3]:
            self.assertEqual(at.get((x, y)), 255)
        # Straight pieces would end at 12 and a half. On its way round the curve goes higher.
        self.assertEqual(at.get((20, 11)), 255)
        self.assertNotIn((4, 10), at)
        self.assertNotIn((20, 30), at, "it is not filled")

    def test_the_pen_gets_wider_along_a_curve(self):
        at = ink(draw_letters.draw([[(20, 5, 4), (20, 45, 12), (20, 55, 12)]], 40))
        wide = [sum(at.get((x, y), 0) for x in range(40)) / 255 for y in (15, 25, 35)]
        for got, wanted in zip(wide, (6, 8, 10), strict=True):
            self.assertAlmostEqual(got, wanted, delta=0.7)

    def test_a_sharp_bend_is_round_outside(self):
        # The pen is 10 wide, so there is ink 5 pixels around the point of the V, too.
        at = ink(draw_letters.draw([[(10, 10, 10), (20, 40, 10), (30, 10, 10)]], 40))
        self.assertEqual(at.get((20, 43)), 255)

    def test_a_stroke_that_goes_nowhere_is_a_dot(self):
        dot = draw_letters.draw([[(10, 10, 6)]], 20)
        self.assertEqual(draw_letters.draw([[(10, 10, 6), (10, 10, 6)]], 20), dot)
        self.assertEqual(draw_letters.draw([[(10, 10, 6), (10, 10, 6), (10, 10, 6)]], 20), dot)

    def test_strokes_that_cross_are_one_letter(self):
        one, other = [(5, 20, 6), (35, 20, 6)], [(20, 5, 6), (20, 35, 6)]
        both = ink(draw_letters.draw([one, other], 40))
        self.assertEqual(both[20, 20], 255)
        self.assertEqual({at for at, dark in both.items() if dark == 255} >= {(10, 20), (30, 20), (20, 10), (20, 30)}, True)

    def test_a_dot(self):
        at = ink(draw_letters.draw([[(10, 10, 6)]], 20))
        self.assertEqual(at[10, 10], 255)
        self.assertTrue(all(6 <= x <= 13 and 6 <= y <= 13 for x, y in at))


class Packing(unittest.TestCase):
    """The file the app reads (src/hostfont.c): what each letter is, and the pixels of those that are ours."""

    def test_a_letter_of_the_games_is_only_named(self):
        packed = draw_letters.pack({"\u0410": Letter("A"), "\u042f": Letter("R", mirrored=True)})
        self.assertEqual(packed[:8], b"CCL1" + struct.pack("<I", 2))
        first, second = struct.iter_unpack("<2I3h3H", packed[8:])
        self.assertEqual(first, (0x410, ord("A"), 0, 0, 0, 0, 0, 0))
        self.assertEqual(second, (0x42f, ord("R"), 0, 0, 0, 0, 0, 1))

    def test_a_letter_of_ours_has_its_pixels(self):
        strokes = [[(10, 10, 6), (10, 40, 6)]]
        picture = draw_letters.draw(strokes, 20)
        packed = draw_letters.pack({"\u0413": Letter(advance=20, strokes=strokes)})
        head = struct.unpack_from("<2I3h3H", packed, 8)
        self.assertEqual(head, (0x413, 0, 6, 9, 20, 8, 32, 0))
        self.assertEqual(packed[8 + struct.calcsize("<2I3h3H"):], b"".join(row[::4] for row in picture.rows))

    def test_strokes_over_a_letter_of_the_games_cannot_be_packed(self):
        # The app does not put one picture over another. Nobody would see that they are missing.
        with self.assertRaisesRegex(draw_letters.Failed, "\u0419"):
            draw_letters.pack({"\u0419": Letter("N", strokes=[[(10, 10, 6)]])})


class Ukrainian(unittest.TestCase):
    def test_every_letter_is_there(self):
        letters = "\u0410\u0411\u0412\u0413\u0490\u0414\u0415\u0404\u0416\u0417\u0418\u0406\u0407\u0419\u041a\u041b\u041c\u041d\u041e\u041f\u0420\u0421\u0422\u0423\u0424\u0425\u0426\u0427\u0428\u0429\u042c\u042e\u042f"
        self.assertEqual(set(draw_letters.read(ROOT / "data" / "font" / "uk.txt")), set(letters + letters.lower()))


if __name__ == "__main__":
    unittest.main()
