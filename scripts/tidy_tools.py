"""Deletes the build tools that only the setup needed from the folder of a game on Windows. Nothing goes by a pattern: windows-tools.txt names
every part of the downloaded tools with its size. A folder that holds anything else stays whole.

The game is ready before this begins and stays playable at every step: a part is first moved aside in one step and deleted afterwards. Whatever a crash or
a full disk interrupts goes on at a later start. From my released ports, WRC 4 and its siblings (MIT, PipeKnight).

tidy_tools.py --make FOLDER writes windows-tools.txt from llvm-mingw.zip, cmake.zip, ninja.zip and the folder's downloads/*.zip: necessary whenever
portable.ps1 or libraries.py takes another version. tests/setup_tidy.py notices that."""
import argparse
import hashlib
from pathlib import Path, PurePosixPath
import re
import shutil
import zipfile

LIST = Path(__file__).with_name("windows-tools.txt")


def listing(files):
    """A checksum of names and sizes, from pairs of both."""
    return hashlib.sha256("".join(f"{name}\t{size}\n" for name, size in sorted(files)).encode()).hexdigest()


def is_ours(part, wanted):
    if len(wanted) == 1:
        return part.is_file() and part.stat().st_size == int(wanted[0])
    if not part.is_dir():
        return False
    found = [(f.relative_to(part).as_posix(), f.stat().st_size) for f in part.rglob("*") if f.is_file()]
    return listing(f for f in found if f[0] != ".installed") == wanted[1]


def tools(portable, downloads):
    """Windows: the compiler stays, because the game compiles vector programs that turn up while it runs. What it has for other processors and systems
    and its debugger go, and so do CMake, Ninja and the downloaded archives. The start program brings those back when a setup needs them."""
    trash, stamp, going = portable / ".tidy", None, []
    try:
        shutil.rmtree(trash, ignore_errors=True)
        for line in LIST.read_text(encoding="utf-8").splitlines():
            kind, name, *wanted = line.split("\t")
            if kind == "tool":  # the parts that follow belong to this archive; another version of the tool is left alone
                mark = portable / name / ".installed"
                stamp = mark.is_file() and mark.read_text(encoding="utf-8", errors="replace").strip().lower() == wanted[0]
            elif kind == "download":
                if is_ours(downloads / name, wanted):
                    going.append(downloads / name)
            elif stamp and is_ours(portable / name, wanted):
                going.append(portable / name)
        if {portable / "cmake", portable / "ninja"} & set(going):  # first, so that the start program does not fetch them at once
            (portable / "tidied.txt").write_text("CMake, Ninja and the downloads were deleted after the setup. A setup downloads them again, about 115 MB.\n")
        for number, part in enumerate(going):
            trash.mkdir(exist_ok=True)
            try:
                part.rename(trash / str(number))
            except OSError:
                pass  # in use; it stays
        if downloads.is_dir() and not any(downloads.iterdir()):
            downloads.rmdir()
    except OSError:
        pass
    shutil.rmtree(trash, ignore_errors=True)


def unneeded(name):
    """Which parts of llvm-mingw a program for 64-bit Windows can be compiled without: path of a whole folder, True for a single file, or None."""
    whole = re.match(r"((?:aarch64|armv7|i686)-w64-mingw32|python|lib/clang/\d+/lib/linux)/", name)
    if whole:
        return whole[1]
    return True if re.fullmatch(r"bin/((aarch64|armv7|i686|arm64ec)-.*|.*lldb.*|clangd.*|clang-tidy.*|libpython.*)|lib/clang/\d+/lib/windows/.*-(aarch64|arm|arm64ec|i386)\..*", name) else None


def make(folder):
    lines = []
    for tool in ("llvm-mingw", "cmake", "ninja"):
        path = folder / f"{tool}.zip"
        lines.append(f"tool\t{tool}\t{hashlib.sha256(path.read_bytes()).hexdigest()}")
        with zipfile.ZipFile(path) as archive:
            files = [(i.filename, i.file_size) for i in archive.infolist() if not i.is_dir()]
        if len({name.split("/")[0] for name, _ in files}) == 1 and "/" in files[0][0]:
            files = [(name.split("/", 1)[1], size) for name, size in files]
        if tool != "llvm-mingw":
            lines.append(f"part\t{tool}\t{len(files)}\t{listing(files)}")
            continue
        folders = {}
        for name, size in sorted(files):
            part = unneeded(name)
            if part is True:
                lines.append(f"part\t{tool}/{name}\t{size}")
            elif part:
                folders.setdefault(part, []).append((PurePosixPath(name).relative_to(part).as_posix(), size))
        lines += [f"part\t{tool}/{name}\t{len(inner)}\t{listing(inner)}" for name, inner in folders.items()]
    lines += [f"download\t{path.name}\t{path.stat().st_size}" for path in sorted((folder / "downloads").glob("*.zip"))]
    LIST.write_bytes(("\n".join(lines) + "\n").encode())
    print(f"{len(lines)} lines in {LIST}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--make", type=Path, metavar="FOLDER", required=True)
    make(parser.parse_args().make)
