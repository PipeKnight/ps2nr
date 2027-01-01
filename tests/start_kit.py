"""The start program of a game comes from its profile (scripts/start_program.py). Made-up games; on Windows the program is compiled and asked a few questions.

    python tests/start_kit.py"""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "scripts"))
from game_profile import load, parse  # noqa: E402
import start_program  # noqa: E402

SMALL = 'schema = 1\ngame = "made-up"\ntitle = "Made-up: The \\"Game\\" \\u00dc"\n[[disc]]\nserial = "SLES-00000"\n'
WHOLE = SMALL + """also = ["LOADER.00"]
[[disc]]
serial = "SLUS-00000"
[start]
title = "Made-up Recomp"
folder = "MadeUp Files"
card = "Made.ps2"
variable = "MADE"
images = ["iso", "bin"]
note = "One line.\\nAnother \\\\ line."
space = [100, 50]
[[start.setting]]
name = "controls"
label = "Controls"
choices = [["Controller"], ["Wheel", "--controls wheel"]]
"""
failed = 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else more, flush=True)


def make(folder, text, *more, version="1.2.3-dev"):
    (folder / "made-up.toml").write_text(text, encoding="utf-8")
    command = [sys.executable, "-B", ROOT / "scripts/start_program.py", "--profile", folder / "made-up.toml", "--version", version, "--support", folder / "support", "--out", folder / "out", *more]
    run = subprocess.run(command, capture_output=True, text=True, errors="replace", timeout=120)
    return run.returncode, run.stdout + run.stderr


def refused(what, words, done):
    check(done[0] == 1 and words in done[1] and "Traceback" not in done[1], "refused: " + what, str(done))


def main():
    source = start_program.launcher(parse(SMALL, "made-up"), "1.0.0", "setting\tvsync\tVSync\n")
    check('"MadeupTheGameRecomp", "MADE_UP", "MadeupTheGame.ps2", 2560L << 20, 512L << 20' in source, "an almost empty profile is enough", source)
    check('\\"Game\\" \\u00dc, Europe, SLES-00000", "SLES_000.00|SLES-00000")' in source and source.isascii(), "quotes and letters outside ASCII", source)
    source = start_program.launcher(parse(WHOLE, "made-up"), "1.0.0", "")
    for words in ('"Made-up Recomp", "MadeUp Files", "MADE", "Made.ps2", 100L << 20, 50L << 20', ': Europe, SLES-00000, or USA, SLUS-00000"',
                  '"SLES_000.00|SLES-00000", "LOADER.00|SLES-00000", "SLUS_000.00|SLUS-00000"', 'Kinds = "*.iso;*.bin"', 'Another \\\\ line.',
                  'StartWindow.Setting("controls", "Controls", "Controller", "Wheel|--controls wheel")'):
        check(words in source, "in Launcher.cs: " + words, source)
    installer = start_program.installer()
    check(all(word in installer for word in ("function Start-Main", "llvm-mingw-", "'cmake-", "ninja-win.zip", "python-3.", "$ForGame")), "the installer for a player has the four tools")
    check(not re.search(r"bypass|mingit-|frippery|Write-EnvFiles|shell\.cmd", installer, re.I), "and nothing for developers", str(re.findall(r".*(?:bypass|mingit-|frippery|Write-EnvFiles|shell\.cmd).*", installer, re.I)))

    with tempfile.TemporaryDirectory(prefix="start kit ", ignore_cleanup_errors=True) as temp:
        folder = Path(temp).resolve()
        refused("no folder with the setup", "no tools/desktop.py", make(folder, WHOLE))
        (folder / "support/tools").mkdir(parents=True)
        (folder / "support/tools/desktop.py").write_bytes(b"# made up\n")
        refused("a version that Windows cannot take", "1.2.3-dev", make(folder, WHOLE, version="1.2"))
        refused("a game without a disc", "names no [[disc]]", make(folder, SMALL[:SMALL.index("[[disc]]")]))
        refused("an icon that is not there", "no such file", make(folder, WHOLE, "--icon", folder / "none.ico"))
        (folder / "support/Game.ISO").write_bytes(b"")
        refused("a disc image in a package", "must not go into a package", make(folder, WHOLE))
        (folder / "support/Game.ISO").unlink()
        done = make(folder, WHOLE)
        check(done[0] == 0, "made", done[1])
        first = (folder / "out/support.zip").read_bytes()
        os.utime(folder / "support/tools/desktop.py", (1, 1))
        make(folder, WHOLE)
        check(first == (folder / "out/support.zip").read_bytes(), "twice the same")
        with zipfile.ZipFile(folder / "out/support.zip") as archive:
            check(archive.namelist() == ["portable.ps1", "tools/desktop.py"], "the support files", str(archive.namelist()))
        written = (folder / "out/Launcher.cs").read_text(encoding="ascii")
        check('"setting\\tfullscreen\\tDisplay\\n"' in written, "the window has the settings of the engine", written)
        if os.name == "nt":
            program = folder / "out/MadeUp Files-Windows-x64.exe"

            def ask(*options):
                run = subprocess.run([program, *options], capture_output=True, text=True, errors="replace", timeout=60, stdin=subprocess.DEVNULL)
                return run.returncode, run.stdout + run.stderr

            code, said = ask("--version")
            check((code, said.strip()) == (0, "Made-up Recomp 1.2.3-dev"), "the program knows its version", said)
            code, said = ask("--help")
            check(code == 0 and "SLUS-00000 (.iso, .bin)" in said, "and its discs", said)
            code, said = ask("--where", "--data-dir", str(folder / "data"))
            check(code == 0 and str(folder / "data" / "Made.ps2") in said, "and its memory card", said)
            # Two pictures of one disc: the boot program of the first edition under its second name
            image = folder / "disc.iso"
            config = b"BOOT2 = cdrom0:\\LOADER.00;1\r\nVER = 1.00\r\n"
            disc = bytearray(20 * 2048)
            disc[16 * 2048:16 * 2048 + 6] = b"\x01CD001"
            disc[16 * 2048 + 158:16 * 2048 + 162], disc[16 * 2048 + 166:16 * 2048 + 170] = (18).to_bytes(4, "little"), (46).to_bytes(4, "little")
            entry = bytearray(46)
            entry[0], entry[2:6], entry[10:14], entry[32], entry[33:45] = 46, (19).to_bytes(4, "little"), len(config).to_bytes(4, "little"), 12, b"SYSTEM.CNF;1"
            disc[18 * 2048:18 * 2048 + 46], disc[19 * 2048:19 * 2048 + len(config)] = entry, config
            image.write_bytes(disc)
            code, said = ask("--inspect-disc", "--disc", str(image))
            check((code, said.strip()) == (0, "SLES-00000"), "a second boot program belongs to the same edition", said)
            cut = folder / "portable.ps1"
            cut.write_bytes(installer.encode("utf-8-sig"))
            run = subprocess.run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", ROOT / "tests/portable_for_game.ps1", "-Installer", cut], timeout=500, stdin=subprocess.DEVNULL)
            check(run.returncode == 0, "the installer for a player works like the whole one")

    ours = sorted((ROOT / "profiles").glob("*.toml"))  # an exported SDK has none
    for path in ours:
        profile = load(path)
        if profile["start"]["given"]:
            start_program.launcher(profile, "1.0.0", "")
    if ours:
        command = [sys.executable, "-B", ROOT / "scripts/start_program.py", "tourist-trophy", "--version", "1.0.0", "--support", ROOT, "--out", ROOT / "none"]
        run = subprocess.run(command, capture_output=True, text=True, errors="replace", timeout=60)
        check(run.returncode == 1 and "Players have this game already" in run.stderr and not (ROOT / "none").exists(), "a released game needs its names written down", run.stderr)
    print(f"start kit: {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
