"""Moving code from profiles into the engine must leave the games that had it exactly as they were."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
import profile_trees

LINES = [f"line {n}\n" for n in range(1, 31)]
HELPER = "--- /dev/null\n+++ b/host/helper.hpp\n@@ -0,0 +1,2 @@\n+#pragma once\n+int help();\n"
# more context than git writes by itself: an untouched section must stay as it is
SECOND = ("--- a/host/window.cpp\n+++ b/host/window.cpp\n@@ -1,8 +1,9 @@\n line 1\n line 2\n line 3\n line 4\n+second\n line 5\n line 6\n line 7\n line 8\n")


class ProfileTrees(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.top = Path(temp.name)
        self.repo = self.top / "repo"
        for name, text in {"CMakeLists.txt": "project(x)\n", "host/window.cpp": "".join(LINES), "profiles/one.diff": HELPER,
                           "profiles/two.diff": HELPER + SECOND, "profiles/none.diff": ""}.items():
            path = self.repo / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(text.encode())
        self.git("init", "-q")
        self.commit()

    def git(self, *args):
        subprocess.run(["git", "-C", self.repo, "-c", "user.name=t", "-c", "user.email=t@example.invalid", "-c", "core.autocrlf=false",
                        "-c", "commit.gpgsign=false", *args], check=True, stdout=subprocess.DEVNULL)

    def commit(self):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "x", "--allow-empty")

    def profile(self, name):
        return (self.repo / "profiles" / f"{name}.diff").read_bytes().decode()

    def trees(self, name):
        out = self.top / name
        self.assertEqual(profile_trees.unpack(out, self.repo), ["none", "one", "two"])
        return out

    def content(self, out, game):
        return {path: (out / game / path).read_bytes() for path in profile_trees.files(out / game)}

    def test_without_an_edit_nothing_changes(self):
        profile_trees.pack(self.trees("a"), self.repo)
        self.assertEqual((self.profile("one"), self.profile("two"), self.profile("none")), (HELPER, HELPER + SECOND, ""))

    def test_a_shared_file_leaves_its_games_as_they_were(self):
        out = self.trees("a")
        before = {game: self.content(out, game) for game in ("one", "two")}
        (out / "base/host/helper.hpp").write_bytes((out / "one/host/helper.hpp").read_bytes())
        (out / "none/host/helper.hpp").write_bytes((out / "one/host/helper.hpp").read_bytes())
        profile_trees.pack(out, self.repo)
        self.assertEqual((self.profile("one"), self.profile("two"), self.profile("none")), ("", SECOND, ""))
        self.commit()
        after = self.trees("b")
        for game, content in before.items():
            self.assertEqual(self.content(after, game), content)
        self.assertIn("host/helper.hpp", self.content(after, "none"))

    def test_a_shared_change_is_taken_out_of_a_section(self):
        out = self.trees("a")
        for tree in ("base", "one", "two", "none"):
            path = out / tree / "host/window.cpp"
            path.write_bytes(path.read_bytes().replace(b"line 20\n", b"line twenty\n"))
        profile_trees.pack(out, self.repo)
        self.commit()
        after = self.trees("b")
        self.assertIn(b"line twenty\n", self.content(after, "two")["host/window.cpp"])
        self.assertNotIn("twenty", self.profile("two"))
        self.assertEqual(self.content(out, "two"), self.content(after, "two"))

    def test_a_removed_file_is_refused(self):
        out = self.trees("a")
        (out / "one/host/window.cpp").unlink()
        with self.assertRaisesRegex(ValueError, "removes host/window.cpp"):
            profile_trees.pack(out, self.repo)
        self.assertEqual(self.profile("one"), HELPER)


if __name__ == "__main__":
    unittest.main()
