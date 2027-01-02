"""The start program of a game comes from its profile (scripts/start_program.py). Made-up games; on Windows the program is compiled and asked a few questions.

    python tests/start_kit.py"""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "scripts"))
from game_profile import load, parse  # noqa: E402
import start_program  # noqa: E402
import start_settings  # noqa: E402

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


def make(folder, text, *more, version="1.2.3-dev", own=("--support", "support")):
    (folder / "made-up.toml").write_text(text, encoding="utf-8")
    command = [sys.executable, "-B", ROOT / "scripts/start_program.py", "--system", "windows", "--profile", folder / "made-up.toml", "--version", version, *own[:1], *(folder / name for name in own[1:]), "--out", folder / "out", *more]
    run = subprocess.run(command, capture_output=True, text=True, errors="replace", timeout=120)
    return run.returncode, run.stdout + run.stderr


def shared_setup(folder):
    """With an exported engine, here a stand-in, the package gets the setup that every game shares."""
    def engine(name, game):
        with zipfile.ZipFile(folder / name, "w") as archive:
            archive.writestr("engine-1/PIPEKNIGHT", game + "\n0123\n")
            archive.writestr("engine-1/CMakeLists.txt", "")
        return "--sdk", folder / name

    ready = SMALL + 'vectors = "boot"\n[setup]\nenvironment = { PS2_A = "1" }\nprograms = ["DATA/MAIN.ELF"]\n'
    sdk, text = engine("sdk.zip", "made-up"), SMALL.replace('serial', 'vectors = "drive"\nserial')
    out = folder / "shared"
    done = make(folder, ready, *sdk, "--out", out, own=())
    check(done[0] == 0, "a package from a profile and an engine", done[1])
    with zipfile.ZipFile(out / "support.zip") as archive:
        names, about = archive.namelist(), json.loads(archive.read("game.json"))
    check(names == ["engine.zip", "game.json", "portable.ps1", *(f"tools/{n}" for n in sorted((*start_program.SETUP, *start_program.WINDOWS)))], "has the whole setup", str(names))
    check(about["discs"] == [{"serial": "SLES-00000", "programs": ["SLES_000.00"], "vectors": "boot", "drive": [], "later": ["DATA/MAIN.ELF"]}] and about["environment"] == {"PS2_A": "1"} and about["version"] == "1.2.3-dev", "and knows the game", str(about))
    refused("an engine for another game", "is for other", make(folder, ready, *engine("other.zip", "other"), own=()))
    (folder / "plain.zip").write_bytes(b"no zip")
    refused("an engine that is none", "start program: ", make(folder, ready, "--sdk", folder / "plain.zip", own=()))
    refused("vector programs that the shared setup cannot prepare", "or a tools/desktop.py of its own", make(folder, text, *sdk, own=()))
    route = '\n[[setup.drive]]\npictures = 900\npresses = ["10:cross:5"]\n'
    done = make(folder, text + route, *sdk, "--out", out, own=())
    with zipfile.ZipFile(out / "support.zip") as archive:
        check(done[0] == 0 and json.loads(archive.read("game.json"))["discs"][0]["drive"] == [{"pictures": 900, "presses": ["10:cross:5"], "clock": 17000}], "but with a route it can", done[1])
    for wrong in ('"900:cross:5"', '"10:crss:5"', '"10:lx:256:5"', "10"):
        try:
            parse(text + route.replace('"10:cross:5"', wrong), "made-up")
            check(False, f"refused in a route: {wrong}")
        except ValueError as error:
            check("is no press such as" in str(error), f"refused in a route: {wrong}", str(error))
    for wrong in ('"cdrom0:MAIN.ELF"', '"../MAIN.ELF"', '"A/MAIN.ELF", "B/main.elf"', "5"):
        try:
            parse(text + f"\n[setup]\nprograms = [{wrong}]\n", "made-up")
            check(False, f"refused as programs: {wrong}")
        except ValueError as error:
            check("programs holds files" in str(error) or "same file name" in str(error), f"refused as programs: {wrong}", str(error))
    named = parse(text.replace('"drive"', '"boot"', 1) + route + 'discs = ["SLES-00000"]\n', "made-up")
    check(named["setup"]["drive"][0]["discs"] == ["SLES-00000"], "an edition of another kind can have a route when it is named")
    try:
        parse(text.replace('"drive"', '"boot"', 1) + route, "made-up")
        check(False, "refused: a route without an edition that takes it")
    except ValueError as error:
        check("with vectors" in str(error), "refused: a route without an edition that takes it", str(error))
    done = make(folder, text, *sdk, "--out", out)
    with zipfile.ZipFile(out / "support.zip") as archive:
        check(done[0] == 0 and archive.read("tools/desktop.py") == b"# made up\n" and "tools/setup_kit.py" in archive.namelist(), "a game's own setup takes the place of the shared one", done[1])
    (folder / "support/game.json").write_text("{}")
    refused("a file that the engine brings", "comes from the engine", make(folder, ready, *sdk))
    (folder / "support/game.json").unlink()


def refused(what, words, done):
    check(done[0] == 1 and words in done[1] and "Traceback" not in done[1], "refused: " + what, str(done))


def appimage():
    """The tool for AppImages refuses letters outside ASCII. Here a stand-in for it; tests/whole_setup.py has the real one on Linux."""
    import libraries
    import unix_package
    with tempfile.TemporaryDirectory(prefix="out ü [1] ") as out:
        out, asked = Path(out), []

        def fetch(address, expected, folder, say):
            folder.mkdir(exist_ok=True)
            (folder / address.rsplit("/", 1)[1]).write_bytes(b"made up")
            return folder / address.rsplit("/", 1)[1]

        def tool(command, **options):
            asked.extend([str(options["cwd"]), *map(str, command)])
            Path(command[-1]).write_bytes((Path(command[-2]) / "AppRun").read_bytes() + Path(command[-3]).read_bytes())

        old = libraries.fetch, unix_package.subprocess
        libraries.fetch, unix_package.subprocess = fetch, SimpleNamespace(run=tool)
        try:
            image = unix_package.appimage([("AppRun", b"start, ")], out, "MadeUp")
        finally:
            libraries.fetch, unix_package.subprocess = old
        check(asked and all(word.isascii() for word in asked), "the tool for AppImages gets plain paths only", str(asked))
        check(image == out / "MadeUp-Linux-x64.AppImage" and image.read_bytes() == b"start, made up" and not Path(asked[0]).exists(), "its result goes into the folder with any name, and nothing is left behind")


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

    at = installer.find("\nImport-Module Microsoft.PowerShell.Management, Microsoft.PowerShell.Utility\n")
    check(0 < at < installer.index("\n$tools = "), "it loads its modules by name, so that no start looks through all others")

    with tempfile.TemporaryDirectory(prefix="start kit ", ignore_cleanup_errors=True) as temp:
        folder = Path(temp).resolve()
        (folder / "support/tools").mkdir(parents=True)
        refused("no setup in the folder", "no tools/desktop.py", make(folder, WHOLE))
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
        offered = [row for row in start_settings.rows(ROOT, start_settings.settings(start_program.text_of(ROOT / "scripts/start_settings.toml"))) if row[0] == "setting"]
        check(offered and all(json.dumps("\t".join(row) + "\n") in written for row in offered), "the window has the settings of the engine", f"{offered}\n{written}")
        shared_setup(folder)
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
    appimage()
    print(f"start kit: {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
