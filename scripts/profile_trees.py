"""Unpack the engine and every profile into full source trees, and pack edited trees back into profiles/.

    python scripts/profile_trees.py unpack DIR      DIR/base is the engine, DIR/<game> the engine with that profile
    python scripts/profile_trees.py pack DIR        writes DIR/base to the checkout and each game's difference to profiles/

To share code, move it from the games' trees into DIR/base. A game's tree that did not change keeps its SDK byte for byte: its
profile only states less. A section of a profile whose two sides did not change is written back as it was. Check the result with
scripts/check_profiles.py --control REVISION. Game data never belongs in these trees.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import io
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[1]
PARTS = ["CMakeLists.txt", "LICENSE", "cmake", "host", "recomp", "runtime", "scripts", "tests", "pcsx2-gs", "tools", "profiles"]
SECTION = re.compile(rb"(?m)^(?=--- [^\n]+\n\+\+\+ b/)")


def sections(text):
    """The parts of a profile by path, in their order."""
    found = {}
    for part in SECTION.split(text):
        if part:
            path = re.match(rb"--- [^\n]+\n\+\+\+ b/([^\n]+)\n", part)[1].decode()
            if path in found:
                raise ValueError(f"{path} is changed twice")
            found[path] = part
    return found


def tree_env(tree):
    env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
    env["GIT_CEILING_DIRECTORIES"] = str(Path(tree).resolve().parent)
    return env


def unpack(out, repo=ROOT, revision="HEAD"):
    out = Path(out).resolve()
    out.mkdir(parents=True)  # an existing folder may hold somebody's edits
    present = subprocess.check_output(["git", "-C", repo, "ls-tree", "--name-only", revision, *PARTS], text=True).split()
    data = subprocess.check_output(["git", "-C", repo, "-c", "core.autocrlf=false", "archive",
                                    "--format=tar", revision, *present])
    base = out / "base"
    base.mkdir()
    with tarfile.open(fileobj=io.BytesIO(data)) as tar:
        for entry in tar:
            if entry.isfile():
                path = base / entry.name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(tar.extractfile(entry).read())
    kept = out / "profiles"
    (base / "profiles").rename(kept)
    shutil.copytree(base, out / ".base")  # to see later what was edited

    def one(profile):
        tree = out / profile.stem
        shutil.copytree(base, tree)
        if profile.stat().st_size:
            subprocess.run(["git", "-c", "core.autocrlf=false", "apply", "--no-index", "--whitespace=nowarn", profile], cwd=tree,
                           env=tree_env(tree), check=True)

    games = sorted(kept.glob("*.diff"))
    with ThreadPoolExecutor(4) as pool:
        list(pool.map(one, games))
    return [game.stem for game in games]


def files(tree):
    return {path.relative_to(tree).as_posix() for path in Path(tree).rglob("*") if path.is_file()}


def section(base, game, path):
    """One file's difference in the plain form that the profiles use."""
    old, new = base / path, game / path
    if not new.is_file():
        raise ValueError(f"{game.name} removes {path}; a profile cannot say that")
    run = subprocess.run(["git", "-c", "core.autocrlf=false", "diff", "--no-index", "--no-color", "--no-ext-diff", "--diff-algorithm=myers",
                          "--", old if old.is_file() else os.devnull, new], stdout=subprocess.PIPE, env=tree_env(base))
    if run.returncode not in (0, 1):
        raise RuntimeError(f"git diff failed for {path}")
    at = run.stdout.find(b"\n@@ ")
    if at < 0:
        raise ValueError(f"{game.name}: {path} cannot be written as text")
    body = re.sub(rb"(?m)^(@@ -[0-9,]+ \+[0-9,]+ @@)[^\n]*$", rb"\1", run.stdout[at + 1:])
    start = f"--- a/{path}" if old.is_file() else "--- /dev/null"
    return f"{start}\n+++ b/{path}\n".encode() + body


def pack(out, repo=ROOT):
    out, repo = Path(out).resolve(), Path(repo)
    base, before = out / "base", out / ".base"
    engine = files(base)
    same = {path for path in engine if (before / path).is_file() and (before / path).read_bytes() == (base / path).read_bytes()}

    def one(profile):
        game, old = out / profile.stem, sections(profile.read_bytes())
        original = None
        changed = [path for path in files(game) | engine if not (base / path).is_file() or not (game / path).is_file()
                   or (game / path).read_bytes() != (base / path).read_bytes()]
        parts = {}
        for path in changed:
            parts[path] = section(base, game, path)
            if path in old and (path in same or not (base / path).is_file() and not (before / path).is_file()):
                # keep the text of a section that still says the same
                original = original or out / ".check" / profile.stem
                copy = original / path
                copy.parent.mkdir(parents=True, exist_ok=True)
                if (base / path).is_file():
                    copy.write_bytes((base / path).read_bytes())
                subprocess.run(["git", "-c", "core.autocrlf=false", "apply", "--no-index", "--whitespace=nowarn", "-"], cwd=original,
                               env=tree_env(original), input=old[path], check=True)
                if copy.read_bytes() == (game / path).read_bytes():
                    parts[path] = old[path]
        order = [path for path in old if path in parts] + sorted(path for path in parts if path not in old)
        return profile.name, b"".join(parts[path] for path in order)

    shutil.rmtree(out / ".check", ignore_errors=True)
    with ThreadPoolExecutor(4) as pool:
        done = list(pool.map(one, sorted((out / "profiles").glob("*.diff"))))
    shutil.rmtree(out / ".check", ignore_errors=True)
    for name, text in done:  # everything worked: only now touch the checkout
        (repo / "profiles" / name).write_bytes(text)
    for path in sorted(engine - same):
        (repo / path).parent.mkdir(parents=True, exist_ok=True)
        (repo / path).write_bytes((base / path).read_bytes())
    for path in sorted(files(before) - engine):
        (repo / path).unlink()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=("unpack", "pack"))
    parser.add_argument("folder", type=Path)
    parser.add_argument("--revision", default="HEAD")
    args = parser.parse_args()
    if args.command == "unpack":
        print(len(unpack(args.folder, revision=args.revision)), "profiles unpacked")
    else:
        pack(args.folder)
