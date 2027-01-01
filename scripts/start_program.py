"""Makes the Windows start program of a game from its profile: Launcher.cs, its support files, and on Windows the EXE itself.

    python scripts/start_program.py wrc-3 --version 1.2.0 --support FOLDER --out FOLDER
    python scripts/start_program.py --profile my-game.toml --version 0.1.0 --support FOLDER --out FOLDER [--source EXPORTED_SDK] [--icon my.ico]

--support is a folder with tools/desktop.py, the game's own setup, and whatever that needs. docs/start-program.md says what the start program expects
of it. The tool installer comes from scripts/portable.ps1, without the parts for developers. The settings of the window are those that the engine in
--source has (default: this one). The names come from [start] in the profile (scripts/game_profile.py).

Nothing that belongs to a game goes into the program: a package must not hold a disc image, a memory card or generated game code. This refuses the usual
kinds of such files, but it does not look into them."""
import argparse
import io
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import zipfile

from game_profile import ProfileError, load
import start_settings

ROOT = Path(__file__).resolve().parents[1]
SCRIPTS = Path(__file__).resolve().parent
KIT = ("StartProgram.cs", "StartWindow.cs", "GameFolder.cs", "DiscImage.cs")
REGIONS = {"SLUS": "USA", "SCUS": "USA", "SLES": "Europe", "SCES": "Europe", "SLPS": "Japan", "SLPM": "Japan", "SCPS": "Japan",
           "SLKA": "Korea", "SCKA": "Korea", "SLAJ": "Asia", "SCAJ": "Asia"}
NOT_OURS = (".iso", ".bin", ".mdf", ".img", ".chd", ".ps2", ".state", ".elf", ".irx")


class KitError(ValueError):
    pass


def text_of(path):
    """The same text on every system, whatever line endings the checkout has"""
    return path.read_text(encoding="utf-8-sig").replace("\r\n", "\n")


def installer():
    """scripts/portable.ps1 without its head and its parts for developers, which a player's program has no use for. Virus scanners look at them closely."""
    lines, out, skipping = text_of(SCRIPTS / "portable.ps1").split("\n"), [], False
    for line in lines[lines.index("param("):]:
        mark = line.strip()
        if mark in ("# <developers>", "# </developers>"):
            if skipping == (mark == "# <developers>"):
                raise KitError("scripts/portable.ps1: the marks for developers do not fit together")
            skipping = not skipping
        elif not skipping:
            out.append(line)
    text = "\n".join(out)
    if skipping or "bypass" in text.lower() or "mingit-" in text.lower():
        raise KitError("scripts/portable.ps1: a part for developers has lost its marks")
    return "# The tool installer of ps2nr (MIT, PipeKnight), scripts/portable.ps1, without its parts for developers\n" + text


def discs_in_words(profile):
    """Some Game, Europe, SLES-00000. Or with more editions: Some Game: USA, SLUS-00000, or Europe, SLES-00000"""
    words = [", ".join(filter(None, (REGIONS.get(d["serial"][:4]), d["serial"]))) for d in profile["discs"]]
    if len(words) == 1:
        return f"{profile['title']}, {words[0]}"
    return f"{profile['title']}: {', '.join(words[:-1])}, or {words[-1]}"


def quoted(text):
    """A C# string; ASCII, so that no compiler takes it for another code page"""
    return json.dumps(text)


def launcher(profile, version, window):
    """Launcher.cs. window: the list from start_settings.py"""
    start = profile["start"]
    number = re.fullmatch(r"(\d{1,4}\.\d{1,4}\.\d{1,4})(-[0-9A-Za-z.-]+)?", version)
    if not number:
        raise KitError(f"--version {version}: has to look like 1.2.3 or 1.2.3-dev")
    if not profile["discs"]:
        raise KitError(f"{profile['game']}.toml: names no [[disc]], so no disc image would be accepted")
    programs = [f"{name}|{d['serial']}" for d in profile["discs"] for name in (d["boot"], *d["also"])]
    own = [f"new StartWindow.Setting({', '.join(quoted(t) for t in (s['name'], s['label'], *('|'.join(c) for c in s['choices'])))})" for s in start["setting"]]
    rows = [f"Kinds = {quoted(';'.join('*.' + kind for kind in start['images']))}"]
    if start["note"]:
        rows.append(f"Note = {quoted(start['note'])}")
    if own:
        rows.append("Own = new[] {" + ",\n                ".join(own) + "}")
    rows.append("List = " + (" +\n                ".join(quoted(line + "\n") for line in window.splitlines()) or '""'))
    title, game = start["title"], profile["title"]
    return f"""// Written by scripts/start_program.py of ps2nr from the profile of {profile['game']}. Change the profile, not this file.
using System;
using System.Reflection;

[assembly: AssemblyTitle({quoted(title)})]
[assembly: AssemblyProduct({quoted(title)})]
[assembly: AssemblyDescription({quoted('Builds and starts ' + game + ' from your own PlayStation 2 disc')})]
[assembly: AssemblyVersion("{number[1]}.0")]
[assembly: AssemblyFileVersion("{number[1]}.0")]
[assembly: AssemblyInformationalVersion("{version}")]

class Launcher {{
    [STAThread] static int Main(string[] command) {{
        return new StartProgram({quoted(title)}, {quoted(start['folder'])}, {quoted(start['variable'])}, {quoted(start['card'])}, {start['space'][0]}L << 20, {start['space'][1]}L << 20,
            {quoted(discs_in_words(profile))}, {', '.join(map(quoted, programs))}) {{
            {(',' + chr(10) + '            ').join(rows)}
        }}.Run(command);
    }}
}}
"""


def support(folder):
    """The ZIP inside the program: the same bytes for the same files, on every system"""
    files = {p.relative_to(folder).as_posix(): p for p in sorted(folder.rglob("*")) if p.is_file() and "__pycache__" not in p.parts}
    if "tools/desktop.py" not in files:
        raise KitError(f"{folder}: has no tools/desktop.py")
    if "portable.ps1" in files:
        raise KitError(f"{folder}: portable.ps1 comes from the engine; take it out")
    wrong = [name for name in files if name.lower().endswith(NOT_OURS)]
    if wrong:
        raise KitError(f"{folder}: {wrong[0]} looks like a part of a disc or a player's file, which must not go into a package")
    parts = {name: path.read_bytes() for name, path in files.items()}
    parts["portable.ps1"] = installer().encode("utf-8-sig")
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as archive:
        for name in sorted(parts):
            entry = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            entry.compress_type, entry.create_system, entry.external_attr = zipfile.ZIP_DEFLATED, 3, 0o644 << 16
            archive.writestr(entry, parts[name])
    return out.getvalue()


def compile_program(out, program, icon):
    """With the compiler that is a part of Windows"""
    compiler = Path(os.environ["SystemRoot"], "Microsoft.NET", "Framework64", "v4.0.30319", "csc.exe")
    if not compiler.is_file():
        raise KitError(f"{compiler} is missing: switch on .NET Framework 4.8 in the features of Windows")
    references = ("System.Windows.Forms", "System.Drawing", "System.IO.Compression", "System.IO.Compression.FileSystem")
    command = [compiler, "/nologo", "/target:exe", "/platform:x64", "/optimize+", *(f"/r:{name}.dll" for name in references), f"/resource:{out / 'support.zip'},Support",
               *([f"/win32icon:{icon}"] if icon else []), f"/out:{program}", out / "Launcher.cs", *(SCRIPTS / name for name in KIT)]
    if subprocess.run(command).returncode:
        raise KitError("The start program does not compile; see the messages above")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game", nargs="?", help="a game of profiles/")
    ap.add_argument("--profile", type=Path, help="the profile of any other game")
    ap.add_argument("--version", required=True)
    ap.add_argument("--support", type=Path, required=True)
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--source", type=Path, default=ROOT)
    ap.add_argument("--icon", type=Path)
    o = ap.parse_args()
    if bool(o.game) == bool(o.profile):
        ap.error("name a game of profiles/, or give the file of another one with --profile")
    try:
        profile = load(o.profile or ROOT / f"profiles/{o.game}.toml")
        if o.game and not profile["start"]["given"]:
            raise KitError(f"{o.game}.toml has no [start]. Players have this game already, so the names of its folder and its memory card have to be written down there")
        if o.icon and not o.icon.is_file():
            raise KitError(f"{o.icon}: there is no such file")
        known = start_settings.settings(text_of(SCRIPTS / "start_settings.toml"))
        window = "".join("\t".join(row) + "\n" for row in start_settings.rows(o.source, known))
        source, packed = launcher(profile, o.version, window), support(o.support.resolve())
        out = o.out.resolve()
        out.mkdir(parents=True, exist_ok=True)
        (out / "Launcher.cs").write_bytes(source.encode("ascii"))
        (out / "support.zip").write_bytes(packed)
        if os.name != "nt":
            print(f"{out}: Launcher.cs and support.zip. The EXE itself is made on Windows")
            return
        program = out / f"{profile['start']['folder']}-Windows-x64.exe"
        compile_program(out, program, o.icon.resolve() if o.icon else None)
        print(program)
    except (KitError, ProfileError, start_settings.ListError, OSError) as error:
        sys.exit(f"start program: {error}")


if __name__ == "__main__":
    main()
