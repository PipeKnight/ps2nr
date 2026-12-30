"""The capability report: every feature once, never a claim the source does not back (scripts/capabilities.py, docs/new-game.md steps 3 and 4)."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
from capabilities import features, header, markdown, report, text
from export_backend import export
from game_profile import ProfileError

LIST = (ROOT / "scripts/features.toml").read_text(encoding="utf-8")
ONE = '[[feature]]\nid = "a.b"\nname = "A"\n'


class List(unittest.TestCase):
    def test_every_feature_appears_once_with_a_known_status(self):
        known = features(LIST)
        lines = report(ROOT, known, "racing")
        self.assertEqual([l[0] for l in lines], [f["id"] for f in known])
        for name, status, detail, proof in lines:
            with self.subTest(name):
                self.assertIn(status, ("working", "unavailable", "needs a game adapter"))
                self.assertTrue(proof if status == "working" else detail)

    def test_another_kind_of_game_gets_no_racing_lines(self):
        known = features(LIST)
        racing = {f["id"] for f in known if "genre" in f}
        self.assertTrue(racing)
        self.assertEqual({l[0] for l in report(ROOT, known, "")}, {f["id"] for f in known} - racing)

    def test_faulty_lists_are_refused(self):
        found = 'found = ["x", "y"]\n'
        for reason, body in {
            "says neither": ONE, "unknown field": ONE + 'state = "working"\n', "either a test or": ONE + found,
            "either a test or the reason": ONE + found + 'test = "t"\nuntested = "u"\n', "missing or adapter": ONE + 'missing = "m"\nadapter = "a"\n',
            "an id of its own": (ONE + 'missing = "m"\n') * 2, "is empty": ONE + 'missing = " "\n', "needs a place": ONE + 'test = "t"\nmissing = "m"\n',
            "genre": ONE + 'missing = "m"\ngenre = "chess"\n', "file, text": ONE + 'found = ["x"]\ntest = "t"\n', "only": 'x = 1\n' + ONE,
        }.items():
            with self.subTest(reason), self.assertRaisesRegex(ProfileError, reason):
                features(body)

    def test_the_page_shows_this_report(self):
        page = ROOT / "docs/new-game.md"
        if not page.exists():
            self.skipTest("an exported SDK holds no docs")
        known = features(LIST)
        self.assertIn("--markdown -->\n" + markdown(known, report(ROOT, known, "racing")) + "<!-- end -->", page.read_text(encoding="utf-8"),
                      "run python scripts/capabilities.py --markdown and put its table into docs/new-game.md")


class Source(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.dir = Path(temp.name)
        (self.dir / "tests").mkdir()
        (self.dir / "tests/suite.txt").write_text("push  a_test\n")
        (self.dir / "code.cpp").write_text("void camera();\n")

    def one(self, more):
        return report(self.dir, features(ONE + more), "")[0][1:]

    def test_the_source_decides(self):
        there, gone = 'found = ["code.cpp", "camera()"]\n', 'found = ["other.cpp", "camera()"]\n'
        self.assertEqual(self.one(there + 'test = "a_test"\nadapter = "the camera"\n'), ("working", "", "a_test"))
        self.assertEqual(self.one(there + 'untested = "why"\nwith = "a card"\n'), ("working", "with a card", "no test: why"))
        self.assertEqual(self.one(gone + 'test = "a_test"\nadapter = "the camera"\n'), ("needs a game adapter", "the camera", ""))
        self.assertEqual(self.one(gone + 'test = "a_test"\nmissing = "not built"\n'), ("unavailable", "not built", ""))
        with self.assertRaisesRegex(ProfileError, "If the feature was moved"):
            self.one(gone + 'test = "a_test"\n')
        with self.assertRaisesRegex(ProfileError, "no_such_test is not in"):
            self.one(there + 'test = "no_such_test"\n')

    def test_the_header_prints_what_the_script_prints(self):
        cxx = shutil.which("clang++") or shutil.which("c++")
        if not cxx:
            self.skipTest("no C++ compiler")
        known = features(LIST)
        body = text(report(ROOT, known, "racing"), known, 'A "Game" \u2013 \\ 100%', [{"serial": "SLES-00000", "boot": "SLES_000.00", "also": [], "tested": []}])
        (self.dir / "capabilities.hpp").write_text(header(body), encoding="utf-8", newline="\n")
        (self.dir / "p.cpp").write_text('#include <cstdio>\n#include "capabilities.hpp"\nint main() { std::fputs(PS2_CAPABILITIES, stdout); }\n')
        subprocess.run([cxx, self.dir / "p.cpp", "-o", self.dir / "p.exe"], check=True)
        self.assertEqual(subprocess.check_output([self.dir / "p.exe"]).decode("utf-8").replace("\r\n", "\n"), body)


@unittest.skipUnless((ROOT / ".git").exists(), "needs the Git checkout, not an exported SDK")
class Export(unittest.TestCase):
    def test_the_sdk_carries_the_report_of_its_game(self):
        rev = subprocess.check_output(["git", "-C", ROOT, "rev-parse", "HEAD"], text=True).strip()
        with tempfile.TemporaryDirectory() as temp:
            for game, new, wants, lacks in (("wrc-4", False, ("game\\tWRC 4\\n", "disc\\tSCES-52389\\tSCES_523.89\\tplayed: 1.00", "display.wide\\tworking"), ()),
                                            ("auto-modellista", False, ("display.wide\\tneeds a game adapter",), ()),
                                            ("a-puzzle-game", True, ("game\\ta-puzzle-game\\n", "saves.cards\\tworking"), ("controls.wheel", "disc\\t"))):
                with self.subTest(game):
                    export(game, rev, Path(temp) / "a.zip", new_game=new)
                    with zipfile.ZipFile(Path(temp) / "a.zip") as sdk:
                        got = sdk.read(f"ps2-native-recomp-{rev}/host/capabilities.hpp").decode("utf-8")
                        self.assertFalse([n for n in sdk.namelist() if "__pycache__" in n])
                    for part in wants:
                        self.assertIn(part, got)
                    for part in lacks:
                        self.assertNotIn(part, got)


if __name__ == "__main__":
    unittest.main()
