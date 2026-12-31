"""The Ukrainian words: data/text/uk.txt, the game's by their numbers, and data/text/uk_vita.txt, the app's own.

With the folder of your own copy's texts in CC_GAME_DIR they are also held against the English ones.
"""

import os
import re
import sys
import unittest
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import draw_letters  # noqa: E402

GAMES = ROOT / "data" / "text" / "uk.txt"
OURS = ROOT / "data" / "text" / "uk_vita.txt"
GAME_DIR = Path(os.environ.get("CC_GAME_DIR", "/nonexistent"))

NOT_UKRAINIAN = "\u044b\u044d\u044a\u0451"

# What src/hostfont.c takes from the game's font, and our letters.
LETTERS = {chr(c) for c in (*range(0x20, 0x7F), *range(0xA0, 0x100), *range(0x2010, 0x2028), *range(0x2190, 0x2194))}
LETTERS |= set(draw_letters.read(ROOT / "data" / "font" / "uk.txt"))

# Words the game or the app has in its files, not translated on purpose.
LEFT_IN_ENGLISH = {*range(82, 88), 582}

# The boxes on the screen were made for English. A line may be this much longer...
TIMES, OR_LETTERS = 1.3, 4
# ...or it is here, with the reason.
LONGER = {
    49: "a level's name: the strip under the map has room for 25 letters (60)",
    51: "the same",
    54: "the same",
    56: "the same",
    93: "the loading screen has nothing else on that line",
    395: "no wider than 394 above it in the settings",
    426: "a heading, German has 17 letters there",
    451: "a button with half of the screen for it, German has 10 letters there",
    599: "the menus have the whole width for a line, German has 21 letters there",
}


def numbered(path: Path) -> dict[int, str]:
    """A number, a tab and the text; a number alone has no text."""
    lines = (line.partition("\t") for line in path.read_text(encoding="utf-8").split("\n") if line)
    return {int(number): text for number, _, text in lines}


def keyed(path: Path) -> dict[str, str]:
    """key = value, as src/strtab.c reads it."""
    found = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        key, equals, value = line.partition("=")
        if equals and not line.lstrip().startswith("#"):
            found[key.strip()] = value.strip()
    return found


def english_keys() -> set[str]:
    """The keys the app asks for."""
    source = "".join(p.read_text(encoding="utf-8") for p in sorted((ROOT / "src").glob("*.c")))
    return set(re.findall(r'"((?:help|pause|vita)\.[a-z0-9_.]*[a-z0-9])"', source))


class Words(unittest.TestCase):
    def setUp(self):
        self.games, self.ours = numbered(GAMES), keyed(OURS)
        self.all = {**self.games, **self.ours}

    def test_every_numbered_line_can_be_read(self):
        lines = GAMES.read_text(encoding="utf-8").removesuffix("\n").split("\n")
        for line in lines:
            self.assertRegex(line, r"\A[1-9]\d*(\t(?:[^\t\\]|\\[nt\\])*)?\Z")
        self.assertEqual(len(lines), len(self.games), "a number is there twice")

    def test_every_key_is_there_once(self):
        lines = [l for l in OURS.read_text(encoding="utf-8").splitlines() if l.strip() and not l.startswith("#")]
        self.assertEqual(len(lines), len(self.ours))
        for line in lines:
            self.assertRegex(line, r"\A[a-z0-9_.]+ = \S.*\Z")

    def test_they_are_in_ukrainian_letters(self):
        for name, text in self.all.items():
            with self.subTest(name=name, text=text):
                self.assertFalse(set(text.lower()) & set(NOT_UKRAINIAN))
                # A Latin letter in a Ukrainian word looks right and is not.
                self.assertNotRegex(text, r"[A-Za-z][\u0400-\u04ff]|[\u0400-\u04ff][A-Za-z]")
                self.assertNotRegex(text, r"\w - \w", "a dash between words is not a hyphen")

    def test_the_font_has_every_letter(self):
        for name, text in self.all.items():
            with self.subTest(name=name, text=text):
                self.assertFalse(set(text) - LETTERS)

    def test_the_buttons_are_the_vitas(self):
        # On the Vita the shield is on L and the magic on R; the right stick goes through the items.
        self.assertRegex(self.games[275], r"\bL\b")
        self.assertRegex(self.games[419], r"\bR\b")
        self.assertRegex(self.ours["help.howto.2.txt1"], r"\bR\b")
        self.assertIn("стік", " ".join(self.games[n] for n in range(145, 149)))
        for name, text in self.all.items():
            with self.subTest(name=name, text=text):
                self.assertNotRegex(text, r"\bZ[LR]\b|[Тт]исни [ABXY]\b")

    def test_the_games_own_english_is_not_here(self):
        # Without a line of its own a text is the player's copy's.
        self.assertFalse(LEFT_IN_ENGLISH & set(self.games))

    def test_everything_the_app_says_is_translated(self):
        asked = english_keys()
        self.assertGreater(len(asked), 60)
        self.assertEqual(asked - set(self.ours), set())

    def test_a_button_and_the_page_it_opens_have_one_name(self):
        options = self.ours["vita.menu.options"]
        self.assertEqual((self.ours["pause.help"], self.games[599]), (options, options))
        self.assertTrue(self.games[850].startswith(options + " > "), self.games[850])

    def test_achievements(self):
        for number in range(1, 13):
            self.assertIn(f"vita.ach.{number}.name", self.ours)
            self.assertIn(f"vita.ach.{number}.how", self.ours)

    def test_how_to_play_says_the_same_in_both_files(self):
        # The numbered table has these words, too: a correction in one is needed in the other.
        same = [("1", ["title", *range(1, 10)], [409, *range(410, 419)]),
                ("2", ["title", *range(1, 9)], [153, *range(419, 427)]),
                ("3", ["title", *range(1, 11)], [427, *range(279, 289)]),
                ("4", ["title", *range(1, 12)], [428, *range(289, 300)]),
                ("5", ["title", *range(1, 15)], [429, *range(300, 314)]),
                ("6", ["title", *range(1, 7)], [430, *range(431, 437)]),
                ("7", ["title", *range(1, 6)], [437, *range(438, 443)])]
        for page, fields, numbers in same:
            for field, number in zip(fields, numbers, strict=True):
                key = f"help.howto.{page}.{field if field == 'title' else f'txt{field}'}"
                with self.subTest(key=key):
                    self.assertEqual(self.ours[key], self.games[number])


class NetworkMessages(unittest.TestCase):
    """The network code says in English what went wrong; src/language.c knows it by how it begins."""

    def setUp(self):
        source = {n: (ROOT / "src" / n).read_text(encoding="utf-8") for n in ("net.c", "lobby.c", "upnp.c", "language.c")}
        self.known = re.findall(r'\{"([^"]+)", "vita\.net\.[a-z_]+"\}', source.pop("language.c"))
        said = r'(?:lost\(|net\.error, sizeof net\.error, |\*why = |\((?:g_)?(?:why|m), sizeof (?:g_)?(?:why|m), |whymax, | : )"([A-Za-z][^"]*)"'
        # (without the details that go in brackets after a message: "tcp 3/11")
        self.said = [text for code in source.values() for text in re.findall(said, code) if not text.endswith(" %d/%d")]

    def test_all_of_them_are_found(self):
        self.assertGreater(len(self.said), 25)
        for one in ("The host said no", "Lost the connection to the host", "couldn't start", "the router said no to %s %d (%d %s)"):
            self.assertIn(one, self.said)

    def test_each_is_translated(self):
        for text in self.said:
            with self.subTest(text=text):
                self.assertTrue(any(text.startswith(known) for known in self.known))

    def test_nothing_else_is(self):
        for known in self.known:
            with self.subTest(known=known):
                self.assertTrue(any(text.startswith(known) for text in self.said))


@unittest.skipUnless((GAME_DIR / "strings_en.txt").exists(), "needs CC_GAME_DIR with strings_en.txt in it")
class NextToEnglish(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        found = keyed(GAME_DIR / "strings_en.txt")
        # (extract_strings.py writes a space at an end as \s, and { twice.)
        cls.english = {int(k): v.replace("\\s", " ").replace("{{", "{") for k, v in found.items() if k.isdigit()}
        cls.ukrainian = numbered(GAMES)

    def each(self, check) -> None:
        for number, english in self.english.items():
            if number not in LEFT_IN_ENGLISH:
                ukrainian = self.ukrainian.get(number, "")
                with self.subTest(number=number, english=english, ukrainian=ukrainian):
                    check(english, ukrainian)

    def test_nothing_is_forgotten(self):
        self.each(lambda english, ukrainian: self.assertEqual(not ukrainian.strip(), not english.strip()))

    def test_digits_are_kept(self):
        def marks(text: str) -> Counter:
            return Counter(re.findall(r"%\w?|\d+", text))

        self.each(lambda english, ukrainian: self.assertEqual(marks(ukrainian), marks(english)))

    def test_a_space_at_the_start_is_kept(self):
        self.each(lambda english, ukrainian: self.assertEqual(ukrainian.startswith(" "), english.startswith(" ")))

    def test_no_line_is_much_longer(self):
        lengths = {n: (len(self.ukrainian[n]), len(e)) for n, e in self.english.items() if n in self.ukrainian}
        longer = {n: both for n, both in lengths.items() if both[0] > max(both[1] * TIMES, both[1] + OR_LETTERS)}
        self.assertEqual({n: both for n, both in longer.items() if n not in LONGER}, {})


if __name__ == "__main__":
    unittest.main()
