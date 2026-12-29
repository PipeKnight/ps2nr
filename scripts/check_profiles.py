"""Export each profile twice, verify metadata and optionally inventory changes."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import zipfile

from export_backend import ROOT, achievement_identity, export


def git(*args):
    return subprocess.check_output(["git", "-C", ROOT, *args])


def commit(ref):
    return git("rev-parse", "--verify", "--end-of-options", ref + "^{commit}").decode().strip()


def profiles(rev):
    paths = git("ls-tree", "--name-only", rev, "profiles/").decode().splitlines()
    result = {Path(p).stem for p in paths if p.endswith(".diff")}
    if not result:
        raise ValueError("No profiles at " + rev)
    return result


def inventory(archive, game, rev):
    prefix = f"ps2-native-recomp-{rev}/"
    files = {}
    with zipfile.ZipFile(archive) as sdk:
        expected = {"PIPEKNIGHT": f"{game}\n{rev}\n".encode(), "host/ra_game.hpp": achievement_identity(game)}
        for path in ("LICENSE", "runtime/src/ipu/NOTICE"):
            expected[path] = git("show", f"{rev}:{path}")
        for entry in sdk.infolist():
            path = entry.filename.removeprefix(prefix)
            if path == entry.filename or path.startswith("profiles/") or path in files:
                raise ValueError(f"{game}: unexpected SDK entry {entry.filename}")
            data = sdk.read(entry)
            if path in expected and data != expected.pop(path):
                raise ValueError(f"{game}: incorrect {path}")
            files[path] = [entry.external_attr >> 16, hashlib.sha256(data).hexdigest()]
        if expected:
            raise ValueError(f"{game}: missing {', '.join(expected)}")
    # The marker includes the revision; validate it above and report it separately.
    marker = files.pop("PIPEKNIGHT")
    return {"marker": marker, "files": files}


def changes(control, candidate):
    return {path: "added" if path not in control else "removed" if path not in candidate else "changed"
            for path in sorted(control.keys() | candidate.keys()) if control.get(path) != candidate.get(path)}


def check(rev, control=None):
    games = profiles(rev)
    if control and profiles(control) != games:
        raise ValueError("Profile sets differ; review additions and removals separately")
    report = {"schema": 1, "revision": rev, "control": control, "profiles": {}}
    with tempfile.TemporaryDirectory() as work:
        first, second = (Path(work) / name / "sdk.zip" for name in ("first", "second"))
        for game in sorted(games):
            digest = export(game, rev, first)
            export(game, rev, second, expected=digest)
            item = inventory(first, game, rev)
            item["archive_sha256"] = digest
            item["profile_sha256"] = hashlib.sha256(git("show", f"{rev}:profiles/{game}.diff")).hexdigest()
            if control:
                item["control_sha256"] = export(game, control, second)
                old = inventory(second, game, control)
                item["changes"] = changes(old["files"], item["files"])
            report["profiles"][game] = item
            print(game, digest, len(item["files"]), "files", flush=True)
    return report


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--revision", default="HEAD")
    cli.add_argument("--control")
    cli.add_argument("--output", type=Path)
    args = cli.parse_args()
    report = check(commit(args.revision), commit(args.control) if args.control else None)
    if args.output:
        with args.output.open("x", encoding="utf-8") as file:
            json.dump(report, file, sort_keys=True, indent=2)
    print(len(report["profiles"]), "reproducible SDKs at", report["revision"])
