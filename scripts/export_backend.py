"""Export an offline game SDK from a local ps2nr checkout. Never read build caches."""
import argparse
import hashlib
import io
import os
from pathlib import Path
import re
import subprocess
import sys
import tarfile
import tempfile
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parent))  # also when imported as scripts.export_backend (.github/check_sdks.py)
from game_profile import load, parse, unprepared  # noqa: E402


ROOT = Path(__file__).resolve().parents[1]

# For revisions from before profiles/GAME.toml, whose exports have to stay as they were. Newer ones take both from that file:
# the service ID, or without a confirmed one only an exact normalized PS2 title.
GAME_IDS = {
    "r-racing-evolution": 22885,
    "toca-race-driver-3": 22388,
    "tokyo-xtreme-racer-3": 20776,
    "tokyo-xtreme-racer-drift-2": 20775,
    "tokyo-xtreme-racer-zero": 20774,
    "wrc-rally-evolved": 19283,
}
ALIASES = {
    "kaido-battle-2": ("kaidoracer", "kaidobattle2chainreaction"),
    "toca-race-driver-2": ("dtmracedriver2", "v8supercars2"),
    "tokyo-xtreme-racer-drift": ("kaidobattle",),
    "tourist-trophy": ("touristtrophytherealridingsimulator",),
    "wrc-3": ("wrc3worldrallychampionship",),
    "wrc-4": ("wrc4worldrallychampionship",),
}


def achievement_identity(game, profile=None):
    agent = "".join(word.capitalize() for word in game.split("-")) + "Recomp"
    number = profile["achievement_id"] if profile else GAME_IDS.get(game)
    if number:
        rule = f"(id) == {number}"
    else:
        names = profile["achievement_names"] if profile else (game.replace("-", ""), *ALIASES.get(game, ()))
        rule = " || ".join(f'(name) == "{name}"' for name in names)
    return (f'#pragma once\n#define PS2_RA_AGENT "{agent}"\n'
            f'#define PS2_RA_MATCH(id, name) ({rule})\n').encode("ascii")


def export(game, revision, archive, expected=None, new_game=False, profile=None):
    if not re.fullmatch(r"[a-z0-9-]+", game) or not re.fullmatch(r"[0-9a-f]{40}", revision):
        raise ValueError("Expected a project slug and a full Git commit")
    archive.parent.mkdir(parents=True, exist_ok=True)
    overlay = f"profiles/{game}.diff"
    inputs = ["CMakeLists.txt", "LICENSE", "cmake", "host", "recomp", "runtime",
              "scripts", "tests", "tools/ps2_disc_toolkit"]
    # A game without a profile gets the engine as it is (docs/new-game.md). It has to be asked for, or come with a file of its own (profile),
    # so that a misspelt name fails.
    described = f"profiles/{game}.toml"
    names = subprocess.check_output(["git", "-C", ROOT, "ls-tree", "--name-only", revision, "--", overlay, described], text=True).split()
    if bool(names) == (new_game or profile is not None):
        raise ValueError(f"{game} already has a profile" if names else f"No profile for {game} at {revision}")
    described_by = None
    if profile is not None:
        described_by = Path(profile).read_bytes()
        known = load(profile)
        if known["game"] != game:
            raise ValueError(f"{profile} is for {known['game']}, not for {game}")
        if unprepared(known):
            raise ValueError(f"{game}: say with vectors = ... how the setup finds the vector programs of {', '.join(unprepared(known))} "
                             "(scripts/game_profile.py). Otherwise they are compiled while the player drives")
    elif described in names:
        described_by = subprocess.check_output(["git", "-C", ROOT, "show", f"{revision}:{described}"])
        known = parse(described_by.decode("utf-8"), game)
        if unprepared(known):  # the games from before this field: said, not refused
            print(f"warning: {game}: nobody has said how the vector programs of {', '.join(unprepared(known))} are prepared", file=sys.stderr)
    else:
        known = None
    found = overlay in names
    if found:
        inputs.append(overlay)
    # Include the offline readers used by tests/synthetic, when present at
    # the pinned revision. Older exports must keep their original hashes.
    if subprocess.check_output(["git", "-C", ROOT, "ls-tree", revision, "--", "tools/qa"]):
        inputs.append("tools/qa")
    data = subprocess.check_output(["git", "-C", ROOT, "-c", "core.autocrlf=false",
                                    "archive", "--format=tar", revision, *inputs])
    with tempfile.TemporaryDirectory(dir=archive.parent) as temp:
        stage = Path(temp).resolve()
        source = stage / "sdk"
        source.mkdir()
        with tarfile.open(fileobj=io.BytesIO(data)) as tar:
            for entry in tar:
                if entry.isdir():
                    continue
                if not entry.isfile() or not (source / entry.name).resolve().is_relative_to(source):
                    raise ValueError(entry.name)
                path = source / entry.name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(tar.extractfile(entry).read())
        patch = source / overlay
        env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
        env["GIT_CEILING_DIRECTORIES"] = str(stage)
        if found and patch.stat().st_size:
            subprocess.run(["git", "-c", "core.autocrlf=false", "apply", "--no-index",
                            "--whitespace=nowarn", patch], cwd=source, env=env, check=True)
        patch.unlink(missing_ok=True)
        (source / "host/ra_game.hpp").write_bytes(achievement_identity(game, known))
        # The revision's own script and list make the capability report, so an old revision keeps its export when they change.
        if (source / "scripts/capabilities.py").is_file():
            about = ["--title", game]
            if described_by is not None:
                (stage / f"{game}.toml").write_bytes(described_by)
                about = ["--profile", stage / f"{game}.toml"]
            made = subprocess.run([sys.executable, "-B", source / "scripts/capabilities.py", "--source", source, "--header", *about], capture_output=True)
            if made.returncode:
                raise ValueError(f"{game}: no capability report: {made.stderr.decode('utf-8', 'replace').strip()}")
            (source / "host/capabilities.hpp").write_bytes(made.stdout)
        (source / "PIPEKNIGHT").write_bytes(f"{game}\n{revision}\n".encode())
        out = stage / "sdk.zip"
        # Stable across Git versions, time zones, Windows file modes and zlib releases.
        with zipfile.ZipFile(out, "w") as z:
            for name in sorted(p.relative_to(source).as_posix() for p in source.rglob("*") if p.is_file()):
                if name.startswith(("pcsx2-gs/", "runtime/src/gs/pcsx2/", "tests/spu2_diff/")) or name in (
                        "scripts/clean_licenses.ps1", "tests/spu2_diff.py",
                        "cmake/pcsx2-gs.cmake", "cmake/pcsx2-gs-shaders.cmake"):
                    raise ValueError(f"Unexpected third-party or maintenance input: {name}")
                entry = zipfile.ZipInfo(f"ps2-native-recomp-{revision}/{name}")
                entry.create_system = 3
                entry.external_attr = (0o100755 if name.endswith(".sh") else 0o100644) << 16
                z.writestr(entry, (source / name).read_bytes())
        digest = hashlib.sha256(out.read_bytes()).hexdigest()
        if expected and digest != expected.lower():
            raise ValueError(f"{game}: unexpected source archive SHA-256: {digest}")
        out.replace(archive)
        return digest


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game")
    parser.add_argument("revision")
    parser.add_argument("output", type=Path)
    parser.add_argument("--sha256")
    parser.add_argument("--new-game", action="store_true", help="export the engine for a game that has no profile yet")
    parser.add_argument("--profile", type=Path, help="GAME.toml of a game that is not in ps2nr (scripts/game_profile.py says what it holds)")
    args = parser.parse_args()
    print(export(args.game, args.revision, args.output, args.sha256, args.new_game, args.profile))
