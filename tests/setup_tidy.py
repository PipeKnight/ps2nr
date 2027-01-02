"""What goes of the build tools on Windows once a game is ready: scripts/tidy_tools.py. Made-up tools; runs on every system. From the tests of my released
ports (MIT, PipeKnight)."""
from pathlib import Path
import re
import sys
import tempfile
from unittest import mock

SCRIPTS = Path(__file__).resolve().parents[1] / "scripts"
sys.path.insert(0, str(SCRIPTS))
import libraries  # noqa: E402
import tidy_tools as tidy  # noqa: E402

failed = 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else f"\n{more}")


# the list belongs to the versions that portable.ps1 and libraries.py fetch
lines = [line.split("\t") for line in tidy.LIST.read_text(encoding="utf-8").splitlines()]
names = {line[1] for line in lines if line[0] == "part"}
installer = (SCRIPTS / "portable.ps1").read_text(encoding="utf-8-sig")
pinned = dict(re.findall(r"Name = '([\w-]+)'.*?Sha256 = '([0-9a-f]{64})'", installer, re.S))
listed = {line[1]: line[2] for line in lines if line[0] == "tool"}
check(set(listed) == {"llvm-mingw", "cmake", "ninja"} and all(pinned.get(name) == value for name, value in listed.items()), "the list is for the tools that are installed; otherwise make it anew (tidy_tools.py --make)", f"{listed}\n{pinned}")
wanted = {url.rsplit("/", 1)[1] for url in (libraries.WGPU.format("windows-x86_64-gnu"), libraries.SDL2[0], libraries.DXC[0])}
check({line[1] for line in lines if line[0] == "download"} == wanted, "and for the libraries", str(wanted))
check({"cmake", "ninja", "llvm-mingw/bin/clangd.exe", "llvm-mingw/i686-w64-mingw32"} <= names, "CMake, Ninja, the debugger and the other processors go")
kept = [n for n in names if "x86_64" in n or "*" in n or ".." in n or n.startswith("/") or re.fullmatch(r"llvm-mingw/bin/(clang(\+\+|-\d+)?\.exe|ld\.lld\.exe|libLLVM-\d+\.dll|libclang-cpp\.dll)", n)]
check(not kept, "the compiler stays: a game can need it while it runs", str(kept))

FILES = {"llvm-mingw/bin/clang++.exe": "keep", "llvm-mingw/bin/clangd.exe": "tool", "llvm-mingw/bin/mine.exe": "keep", "llvm-mingw/python/a.py": "tool", "cmake/bin/cmake.exe": "tool",
         "cmake/share/a.txt": "tool", "ninja/ninja.exe": "tool", "python/python.exe": "keep"}


def go(root, change):
    """The parts that are still there"""
    portable = root / "portable"
    for name, text in FILES.items():
        (portable / name).parent.mkdir(parents=True, exist_ok=True)
        (portable / name).write_text(text)
    for name in "llvm-mingw", "cmake", "ninja":
        (portable / name / ".installed").write_text(name[0] * 64 + "\r\n")
    (root / "downloads").mkdir()
    (root / "downloads/a.zip").write_text("tool")
    change(portable)
    made = root / "list.txt"
    made.write_text("\n".join(["tool\tllvm-mingw\t" + "l" * 64, "part\tllvm-mingw/bin/clangd.exe\t4", "part\tllvm-mingw/python\t1\t" + tidy.listing([("a.py", 4)]),
                               "tool\tcmake\t" + "c" * 64, "part\tcmake\t2\t" + tidy.listing([("bin/cmake.exe", 4), ("share/a.txt", 4)]),
                               "tool\tninja\t" + "n" * 64, "part\tninja\t1\t" + tidy.listing([("ninja.exe", 4)]), "download\ta.zip\t4"]) + "\n")
    with mock.patch.object(tidy, "LIST", made):
        tidy.tools(portable, root / "downloads")
    check(not (portable / ".tidy").exists() and all((portable / n).exists() for n, t in FILES.items() if t == "keep"), f"{root.name}: what is needed stays, and nothing half deleted")
    return {n for n, t in FILES.items() if t == "tool" and (portable / n).exists()}


def theirs(portable):
    (portable / "cmake/share/mine.txt").write_text("x")
    (portable / "llvm-mingw/python/mine.py").write_text("x")
    (portable / "ninja/.installed").write_text("other")
    (portable.parent / "downloads/a.zip").write_text("longer")


with tempfile.TemporaryDirectory(prefix="tidy ü ") as temp:
    plain, mine = Path(temp) / "plain", Path(temp) / "with files of the player"
    left = go(plain, lambda portable: None)
    check(not left and (plain / "portable/tidied.txt").is_file() and not (plain / "downloads").exists(), "the rest is gone, and the start program is told", str(left))
    left = go(mine, theirs)
    check(left == {"llvm-mingw/python/a.py", "cmake/bin/cmake.exe", "cmake/share/a.txt", "ninja/ninja.exe"} and (mine / "downloads/a.zip").exists() and not (mine / "portable/tidied.txt").exists(),
          "a folder with a file of the player, another version and another download are left alone", str(left))
print(f"tidy tools: {failed} failed")
sys.exit(1 if failed else 0)
