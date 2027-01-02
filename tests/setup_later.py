"""The code that a game loads after its boot program, as the setup gets it from the disc (scripts/game_disc.py). Made-up discs, no compiler;
tests/whole_setup.py starts a second program for real on Linux."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import game_disc  # noqa: E402

GAME = {"title": "Made-up Game", "discs": [{"serial": "SLES-00000", "programs": ["SLES_000.00"]}]}
MODULE = b"SNR2" + bytes(range(200))
failed = 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else f"\n{more}")


def disc(folder, name, boot, **files):
    place = folder / name
    place.mkdir()
    for file, data in {"SLES_000.00": boot, **{k.replace("_dot_", "."): v for k, v in files.items()}}.items():
        (place / file).write_bytes(data)
    others = [p for p in sorted(place.iterdir()) if p.name != "SLES_000.00"]
    subprocess.run([sys.executable, ROOT / "scripts/mkiso.py", folder / f"{name}.iso", place / "SLES_000.00", *others], check=True, capture_output=True)
    return folder / f"{name}.iso"


def files_of(folder):
    return {p.relative_to(folder).as_posix(): p.read_bytes() for p in folder.rglob("*") if p.is_file()}


with tempfile.TemporaryDirectory(prefix="setup later ü ") as temp:
    temp = Path(temp)
    archive = b"AFS\0" + struct.pack("<I", 2) + struct.pack("<4I", 64, 8, 96, len(MODULE))
    archive = archive.ljust(64, b"\0") + b"nothing ".ljust(32, b"\0") + MODULE
    elf = b"\x7fELF" + bytes(60)
    image = disc(temp, "modules", elf + b"SNR2", STAGE_dot_REL=MODULE, PACK_dot_AFS=archive, MAIN_dot_ELF=elf + b"main", TEXT_dot_TXT=b"SNR, no module")
    raw = temp / "raw.bin"
    data = image.read_bytes()
    raw.write_bytes(b"".join(b"\x00" + b"\xff" * 10 + b"\x00" + bytes(3) + b"\x01" + data[at:at + 2048] + bytes(288) for at in range(0, len(data), 2048)))
    for path, what in (image, "a plain image"), (raw, "raw sectors"):
        out = temp / f"out {path.stem}"
        (out / "modules").mkdir(parents=True)
        (out / "modules/old.snr").write_bytes(b"of a setup that was closed")
        options = game_disc.Disc(path, GAME).later(out, ["main.elf", "OTHER.ELF"])
        check(options == ["--modules", out / "modules", "--programs", out / "programs"], f"{what}: the translator gets both", str(options))
        check(files_of(out) == {"modules/STAGE.REL.snr": MODULE, "modules/PACK.AFS_0001.snr": MODULE, "programs/MAIN.ELF": elf + b"main"}, f"{what}: the modules, one in an archive, and the program", str({k: len(v) for k, v in files_of(out).items()}))
    plain = disc(temp, "plain", elf, STAGE_dot_REL=MODULE, MAIN_dot_ELF=b"no program")
    check(game_disc.Disc(plain, GAME).later(temp / "none", []) == [], "a game that knows no modules gets none")
    try:
        game_disc.Disc(plain, GAME).later(temp / "none", ["MAIN.ELF"])
        check(False, "a file that is no program is refused")
    except game_disc.kit.WrongDisc as error:
        check("MAIN.ELF is not a program" in str(error), "a file that is no program is refused", str(error))
print(f"later code: {failed} failed")
sys.exit(1 if failed else 0)
