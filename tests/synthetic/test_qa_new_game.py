"""A game without a profile gets the engine as it is, and only when that was asked for (docs/new-game.md, step 1)."""
import io
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
from export_backend import export

OWN = {"PIPEKNIGHT", "host/ra_game.hpp", "host/capabilities.hpp"}  # the only files that name the game


def git(*args):
    return subprocess.check_output(["git", "-C", ROOT, *args])


@unittest.skipUnless((ROOT / ".git").exists(), "needs the Git checkout, not an exported SDK")
class NewGame(unittest.TestCase):
    def setUp(self):
        self.rev = git("rev-parse", "HEAD").decode().strip()
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.out = Path(temp.name)

    def test_the_sdk_is_the_engine(self):
        digest = export("a-game-nobody-ported", self.rev, self.out / "a.zip", new_game=True)
        self.assertEqual(digest, export("a-game-nobody-ported", self.rev, self.out / "b.zip", new_game=True))
        with zipfile.ZipFile(self.out / "a.zip") as sdk:
            files = {name.split("/", 1)[1]: sdk.read(name) for name in sdk.namelist()}
        self.assertFalse([name for name in files if name.startswith("profiles/")])
        self.assertIn(b"a-game-nobody-ported", files["PIPEKNIGHT"])
        engine = {}
        with tarfile.open(fileobj=io.BytesIO(git("-c", "core.autocrlf=false", "archive", "--format=tar", self.rev))) as tar:
            for entry in tar:
                if entry.isfile():
                    engine[entry.name] = tar.extractfile(entry).read()
        self.assertEqual(set(files) - set(engine), {"PIPEKNIGHT"})
        self.assertEqual([name for name in sorted(set(files) - OWN) if files[name] != engine[name]], [])

    def test_a_misspelt_name_is_refused(self):
        with self.assertRaisesRegex(ValueError, "No profile for wrc-33"):
            export("wrc-33", self.rev, self.out / "a.zip")

    def test_a_ported_game_is_not_new(self):
        with self.assertRaisesRegex(ValueError, "already has a profile"):
            export("wrc-3", self.rev, self.out / "a.zip", new_game=True)


if __name__ == "__main__":
    unittest.main()
