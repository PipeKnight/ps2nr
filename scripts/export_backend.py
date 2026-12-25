"""Export an offline game SDK from a local private Git checkout. Never read build caches."""
import argparse
import hashlib
import io
import os
from pathlib import Path
import re
import subprocess
import tarfile
import tempfile
import zipfile


ROOT = Path(__file__).resolve().parents[1]


def export(game, revision, archive, expected=None):
    if not re.fullmatch(r"[a-z0-9-]+", game) or not re.fullmatch(r"[0-9a-f]{40}", revision):
        raise ValueError("Expected a project slug and a full Git commit")
    archive.parent.mkdir(parents=True, exist_ok=True)
    overlay = f"profiles/{game}.diff"
    inputs = ["CMakeLists.txt", "LICENSE", "cmake", "host", "recomp", "runtime",
              "scripts", "tests", "pcsx2-gs", "tools/ps2_disc_toolkit", overlay]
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
        if patch.stat().st_size:
            subprocess.run(["git", "-c", "core.autocrlf=false", "apply", "--no-index",
                            "--whitespace=nowarn", patch], cwd=source, env=env, check=True)
        patch.unlink()
        (source / "PIPEKNIGHT").write_bytes(f"{game}\n{revision}\n".encode())
        out = stage / "sdk.zip"
        # Stable across Git versions, time zones, Windows file modes and zlib releases.
        with zipfile.ZipFile(out, "w") as z:
            for name in sorted(p.relative_to(source).as_posix() for p in source.rglob("*") if p.is_file()):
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
    args = parser.parse_args()
    print(export(args.game, args.revision, args.output, args.sha256))
