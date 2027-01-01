"""The schema of profiles/GAME.toml: what it refuses, and that the export uses it (scripts/game_profile.py)."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
import export_backend
from game_profile import ProfileError, load, parse, unprepared

SMALL = 'schema = 1\ngame = "example-game"\ntitle = "Example Game"\n'
DISC = '[[disc]]\nserial = "SLES-00000"\n'
READY = DISC + 'vectors = "boot"\n'


class Schema(unittest.TestCase):
    def test_an_almost_empty_profile_is_enough(self):
        got = parse(SMALL + DISC, "example-game")
        self.assertEqual(got["discs"], [{"serial": "SLES-00000", "boot": "SLES_000.00", "also": [], "vectors": "", "tested": []}])
        self.assertEqual((got["genre"], got["achievement_id"], got["achievement_names"]), ("", 0, ["examplegame"]))
        self.assertEqual(parse(SMALL, "example-game")["discs"], [])
        self.assertEqual({k: got["start"][k] for k in ("given", "title", "folder", "card", "variable", "images", "space")},
                         {"given": False, "title": "Example Game Recomp", "folder": "ExampleGameRecomp", "card": "ExampleGame.ps2", "variable": "EXAMPLE_GAME", "images": ["iso"], "space": [2560, 512]})

    def test_everything_else_is_refused(self):
        cases = {
            "schema = 1 is the only": SMALL.replace("schema = 1", "schema = 2"),
            "schema = 1 is the only one": SMALL.replace("schema = 1\n", ""),
            "of type int": SMALL.replace("schema = 1", "schema = true"),
            "unknown field 'titel'": SMALL + 'titel = "x"\n',
            "unknown field 'cheats'": SMALL + "[cheats]\n",
            "title is missing": SMALL.replace('title = "Example Game"\n', ""),
            "title has to be of type str": SMALL.replace('"Example Game"', "7"),
            "cannot be shown": SMALL.replace("Example Game", "Example\\u0007Game"),
            "has to be the file's name": SMALL.replace("example-game", "other-game"),
            "unknown genre 'racing '": SMALL + 'genre = "racing "\n',
            "one of the two": SMALL + '[achievements]\nid = 3\nnames = ["a"]\n',
            "give the id or the names": SMALL + "[achievements]\n",
            "above 0": SMALL + "[achievements]\nid = 0\n",
            "different titles in lower case": SMALL + '[achievements]\nnames = ["Example Game"]\n',
            "different titles": SMALL + '[achievements]\nnames = ["a", "a"]\n',
            "different titles in": SMALL + "[achievements]\nnames = []\n",
            "has to look like": SMALL + DISC.replace("-", "_"),
            "serial = ''": SMALL + "[[disc]]\n",
            "is no name of a program": SMALL + DISC + 'boot = "../SLES_000.00"\n',
            "'a/b' is no name": SMALL + DISC + 'also = ["a/b"]\n',
            "MAIN.ELF is already disc 1": SMALL + DISC + 'also = ["MAIN.ELF", "MAIN.ELF"]\n',
            "each once": SMALL + DISC + 'tested = ["1.00", "1.00"]\n',
            "lists versions such as": SMALL + DISC + "tested = [1.0]\n",
            "unknown vectors 'disc'": SMALL + DISC + 'vectors = "disc"\n',
            "vectors has to be of type str": SMALL + DISC + "vectors = true\n",
            "unknown field 'region'": SMALL + DISC + 'region = "PAL"\n',
            "SLES-00000 is already disc 1": SMALL + DISC + DISC,
            "SLES_000.00 is already disc 1": SMALL + DISC + '[[disc]]\nserial = "SLUS-00001"\nboot = "SLES_000.00"\n',
            "has to be a": SMALL + 'disc = ["SLES-00000"]\n',
            "no name for a folder": SMALL + '[start]\nfolder = "a/b"\n',
            "look like ExampleGame.ps2": SMALL + '[start]\ncard = "../x.ps2"\n',
            "look like EXAMPLE_GAME": SMALL + '[start]\nvariable = "1A"\n',
            "images are some of": SMALL + '[start]\nimages = ["exe"]\n',
            "the first one the larger": SMALL + "[start]\nspace = [5, 10]\n",
            "unknown field 'colour'": SMALL + "[start]\ncolour = 1\n",
            "the name 'window' of a setting": SMALL + '[[start.setting]]\nname = "window"\n',
            "two or more choices": SMALL + '[[start.setting]]\nname = "a"\nlabel = "A"\nchoices = [["x"]]\n',
            "options look like": SMALL + '[[start.setting]]\nname = "a"\nlabel = "A"\nchoices = [["x"], ["y", "rm"]]\n',
            "the same options": SMALL + '[[start.setting]]\nname = "a"\nlabel = "A"\nchoices = [["x"], ["y"]]\n',
            "give folder and card": SMALL.replace("Example Game", "\u3042"),
            "Cannot overwrite": SMALL + 'game = "example-game"\n',
        }
        for reason, text in cases.items():
            with self.subTest(reason), self.assertRaisesRegex(ProfileError, reason):
                parse(text, "example-game")


    def test_editions_without_prepared_programs_are_named(self):
        two = SMALL + READY + DISC.replace("SLES-00000", "SLUS-00001")
        self.assertEqual(unprepared(parse(two, "example-game")), ["SLUS-00001"])
        self.assertEqual(unprepared(parse(two + 'vectors = "drive"\n', "example-game")), [])


class Games(unittest.TestCase):
    @unittest.skipUnless((ROOT / "profiles").exists(), "an exported SDK holds no profiles")
    def test_every_overlay_has_a_profile(self):
        games = {p.stem for p in (ROOT / "profiles").glob("*.diff")}
        self.assertTrue(games)
        self.assertEqual(games - {p.stem for p in (ROOT / "profiles").glob("*.toml")}, set())
        for path in sorted((ROOT / "profiles").glob("*.toml")):
            with self.subTest(path.stem):
                self.assertTrue(load(path)["discs"])

    @unittest.skipUnless((ROOT / "profiles").exists(), "an exported SDK holds no profiles")
    def test_the_achievements_stay_those_of_older_exports(self):
        for path in sorted((ROOT / "profiles").glob("*.diff")):
            with self.subTest(path.stem):
                self.assertEqual(export_backend.achievement_identity(path.stem, load(path.with_suffix(".toml"))),
                                 export_backend.achievement_identity(path.stem))


@unittest.skipUnless((ROOT / ".git").exists(), "needs the Git checkout, not an exported SDK")
class Export(unittest.TestCase):
    def setUp(self):
        self.rev = subprocess.check_output(["git", "-C", ROOT, "rev-parse", "HEAD"], text=True).strip()
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.out = Path(temp.name)

    def write(self, text, name="example-game"):
        path = self.out / f"{name}.toml"
        path.write_text(text, encoding="utf-8")
        return path

    def test_a_game_that_is_not_in_ps2nr(self):
        path = self.write(SMALL + "[achievements]\nid = 77\n" + READY)
        digest = export_backend.export("example-game", self.rev, self.out / "a.zip", profile=path)
        self.assertEqual(digest, export_backend.export("example-game", self.rev, self.out / "b.zip", profile=path))
        with zipfile.ZipFile(self.out / "a.zip") as sdk:
            files = {name.split("/", 1)[1]: sdk.read(name) for name in sdk.namelist()}
        self.assertIn(b"(id) == 77", files["host/ra_game.hpp"])
        self.assertFalse([name for name in files if name.startswith("profiles/")])

    def test_an_edition_without_prepared_programs_stops_the_export(self):
        with self.assertRaisesRegex(ValueError, "vector programs of SLUS-00001 "):
            export_backend.export("example-game", self.rev, self.out / "a.zip",
                                  profile=self.write(SMALL + READY + DISC.replace("SLES-00000", "SLUS-00001")))
        self.assertFalse((self.out / "a.zip").exists())

    def test_a_faulty_or_foreign_profile_stops_the_export(self):
        with self.assertRaisesRegex(ValueError, "unknown field"):
            export_backend.export("example-game", self.rev, self.out / "a.zip", profile=self.write(SMALL + "a = 1\n"))
        with self.assertRaisesRegex(ValueError, "not for other-game"):
            export_backend.export("other-game", self.rev, self.out / "a.zip", profile=self.write(SMALL))
        with self.assertRaisesRegex(ValueError, "already has a profile"):
            export_backend.export("wrc-3", self.rev, self.out / "a.zip", profile=self.write(SMALL.replace("example-game", "wrc-3"), "wrc-3"))
        self.assertFalse((self.out / "a.zip").exists())


if __name__ == "__main__":
    unittest.main()
