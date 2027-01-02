"""A game that is not in ps2nr, from its profile to a finished game: everything that a player's setup does, without a line of code for the game.

    python tests/whole_setup.py

A made-up game gets a profile of a few lines, an exported engine and a package (scripts/start_program.py). Its setup (scripts/desktop.py), which on Linux
and macOS is called through the start program of the package, is refused the
wrong discs, closed in the middle of the compiler, started twice at once, finished, damaged, and the game is played for some pictures. The folder has
spaces, brackets and an umlaut in its name. Needs what scripts/port.sh needs, and the libraries that scripts/setup.sh fetched."""
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import threading
import time
import zipfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "scripts"), str(ROOT / "tests")]
import setup_kit as kit  # noqa: E402
from exec_chain import boot_elf, T0, T1, T2, T3, addiu, bne, i_type, li32, lw, sw  # noqa: E402
from run_ahead_elf import pixel_program  # noqa: E402

WORK = ROOT / "build" / "whole setup ü [1]"
PROFILE = """schema = 1
game = "made-up"
title = "Made-up Game"
[[disc]]
serial = "SLES-00000"
vectors = "boot"
[[disc]]
serial = "SLUS-00000"
vectors = "drive"
[setup]
programs = ["SECOND.ELF"]
environment = { PS2_MADE_UP = "one two"%s }
[[setup.drive]]
pictures = 120
presses = ["10:cross:5", "20:lx:255:40"]
""" % (', PS2_SDL_RENDERER = "1"' if sys.platform == "darwin" else "")  # a Mac without a screen: SDL's dummy driver has no Metal window
failed = 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else f"\n{more}", flush=True)


def vector_programs(*numbers):
    """Small programs for vector unit 1: XTOP vi1; IADDIU vi6, vi0, number; the end; the pair that still runs"""
    return b"".join(struct.pack("<8I", 0x800106BC, 0x2FF, 0x10060000 | n, 0x2FF, 0x8000033C, 0x400002FF, 0x8000033C, 0x2FF) for n in numbers)


def boot_program():
    """A program that draws a changing picture for ever, and behind it three vector programs, in the form in which games upload them."""
    code = vector_programs(11, 12, 13)
    program = pixel_program()
    program += bytes(-len(program) % 8 + 4)
    return program + struct.pack("<I", 0x4A000000 | len(code) // 8 << 16) + code + bytes(64)


def packed_program():
    """The same picture, but the vector programs are packed: the program unpacks them, sends them to vector unit 1 and starts all three. Only playing finds them."""
    packet = struct.pack("<4I", 0, 0, 0, 0x4A000000 | 12 << 16) + vector_programs(21, 22, 23) + struct.pack("<4I", *(0x14000000 | at for at in (0, 4, 8)), 0)  # MPG, three MSCAL
    words = struct.unpack(f"<{len(packet) // 4}I", packet)
    xor = T3 << 21 | T1 << 16 | T3 << 11 | 0x26
    code = [*li32(T0, 0x100400), *li32(T1, 0x5A5A5A5A), addiu(T2, 0, len(words)),
            lw(T3, 0, T0), xor, sw(T3, 0x400, T0), addiu(T0, T0, 4), addiu(T2, T2, -1), bne(T2, 0, -6), 0,
            *li32(T0, 0x100800), *li32(T1, 0x10005000)]
    for at in range(0, len(packet), 16):
        code += [i_type(0x1E, T0, T3, at), i_type(0x1F, T1, T3, 0)]  # LQ, SQ to the FIFO of VIF1
    return pixel_program(code, {0x100400: struct.pack(f"<{len(words)}I", *(w ^ 0x5A5A5A5A for w in words))})


def image(name, boot, program=boot_program, **more):
    folder = WORK / name
    folder.mkdir()
    (folder / boot).write_bytes(program())
    (folder / "FILLER.BIN").write_bytes(bytes(3 << 20))
    others = [folder / file.replace("_dot_", ".") for file in more]
    for file, data in zip(others, more.values()):
        file.write_bytes(data)
    subprocess.run([sys.executable, ROOT / "scripts/mkiso.py", WORK / f"{name}.iso", folder / boot, folder / "FILLER.BIN", *others], check=True, capture_output=True)
    return WORK / f"{name}.iso"


def picture():
    """A plain one for the AppImage, 256 x 256"""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 256, 256, 8, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress((b"\0" + b"\x80" * 256) * 256)) + chunk(b"IEND", b"")


def raw(iso):
    """The same disc as a CD copied with 2352 bytes for each sector"""
    data, out = iso.read_bytes(), iso.with_suffix(".bin")
    with out.open("wb") as file:
        for at in range(0, len(data), 2048):
            file.write(b"\x00" + b"\xff" * 10 + b"\x00" + bytes(3) + b"\x01" + data[at:at + 2048] + bytes(288))
    return out


def run(*command, **options):
    done = subprocess.run([str(c) for c in command], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace", **options)
    return done.returncode, done.stdout


def packages(appimage=False):
    """The package for this system, unpacked in WORK, which is made anew"""
    shutil.rmtree(WORK, ignore_errors=True)
    WORK.mkdir(parents=True)
    (WORK / "made-up.toml").write_text(PROFILE, encoding="utf-8")
    revision = subprocess.check_output(["git", "-C", ROOT, "rev-parse", "HEAD"], text=True).strip()
    code, out = run(sys.executable, "-B", ROOT / "scripts/export_backend.py", "made-up", revision, WORK / "engine.zip", "--profile", WORK / "made-up.toml")
    check(code == 0, "the engine is exported for the profile", out)
    more = ()
    if appimage:
        (WORK / "icon.png").write_bytes(picture())
        more = ("--appimage", "--icon", WORK / "icon.png")
    code, out = run(sys.executable, "-B", ROOT / "scripts/start_program.py", "--profile", WORK / "made-up.toml", "--version", "1.0.0", "--sdk", WORK / "engine.zip", "--out", WORK / "out", *more)
    check(code == 0, "the package is made from the profile and the engine alone", out)
    package = WORK / "package"
    if failed:
        return package
    if os.name == "nt":
        with zipfile.ZipFile(WORK / "out/support.zip") as archive:
            archive.extractall(package)
    elif sys.platform == "darwin":  # as the Finder and a browser's download do it
        subprocess.run(["unzip", "-q", WORK / "out/MadeupGameRecomp-macOS-arm64.zip", "-d", package], check=True)
        check(subprocess.run(["codesign", "--verify", "--strict", package / "MadeupGameRecomp.app"]).returncode == 0, "the app keeps its signature in the ZIP")
        check(subprocess.run(["hdiutil", "verify", "-quiet", WORK / "out/MadeupGameRecomp-macOS-arm64.dmg"]).returncode == 0, "and the disk image is whole")
    else:
        with tarfile.open(WORK / "out/MadeupGameRecomp-Linux-x64.tar.gz") as archive:
            archive.extractall(package, filter="tar")
    return package


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="backslashreplace")  # a log of Windows has its own code page otherwise, without most letters
    began = time.monotonic()
    package = packages(appimage=sys.platform == "linux")
    if failed:
        return

    data, base = WORK / "player's data", WORK / "player's data/cache/setup"
    env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2_", "MADE_UP"))}
    env.update(MADE_UP_DATA=str(data), SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    if ccache := shutil.which("ccache"):  # only to make this test faster
        ccache = Path(ccache).as_posix()
        env.update(CMAKE_CXX_COMPILER_LAUNCHER=ccache, CMAKE_C_COMPILER_LAUNCHER=ccache, CCACHE_BASEDIR=str(ROOT), CCACHE_NOHASHDIR="1")
    if os.name == "nt":  # tests/start_program.ps1 has the EXE
        setup = [sys.executable, "-I", "-X", "utf8", "-B", package / "tools/desktop.py"]
    elif sys.platform == "darwin":
        setup = [package / "MadeupGameRecomp.app/Contents/MacOS/MadeupGameRecomp"]
        env["PATH"] = "/usr/bin:/bin:/usr/sbin:/sbin"  # what an app gets; so this is Apple's Python too
    else:
        setup = [package / "MadeupGameRecomp-Linux-x64/AppRun"]
    setup += ["--libraries", ROOT / "third_party"]

    # the disc
    disc, other = image("right", "SLES_000.00"), image("other", "SLES_111.11")
    code, out = run(*setup, "--inspect-disc", "--disc", disc, env=env)
    check(code == 0 and out.strip() == "SLES-00000", "the right disc", out)
    code, out = run(*setup, "--inspect-disc", "--disc", raw(disc), env=env)
    check(code == 0 and out.strip() == "SLES-00000", "the same disc with raw sectors", out)
    code, out = run(*setup, "--prepare", "--disc", other, env=env)
    check(code == 1 and re.search(r"^wrong-input game .*SLES_111\.11; expected is SLES-00000 or SLUS-00000$", out, re.M), "another game's disc", out)
    cut = WORK / "cut.iso"
    cut.write_bytes(disc.read_bytes()[:-(2 << 20)])
    code, out = run(*setup, "--prepare", "--disc", cut, env=env)
    check(code == 1 and "wrong-input game The disc image is not complete" in out, "a copy that ends too early", out)
    code, out = run(*setup, "--direct", "--disc", disc, env=env)
    check(code == 1 and "not set up yet" in out and not list(base.glob("?" * 20)), "--direct never builds", out)

    if sys.platform == "linux":  # unpacked by itself, because a CI computer need not have FUSE
        code, out = run(WORK / "out/MadeupGameRecomp-Linux-x64.AppImage", "--inspect-disc", "--disc", disc, env=dict(env, APPIMAGE_EXTRACT_AND_RUN="1"))
        check(code == 0 and out.strip() == "SLES-00000", "the AppImage starts too", out)

    # closed in the middle of the compiler
    counted = r"^progress [\d.]+ Compiling the game, (\d+) of (\d+)$"
    with subprocess.Popen([str(c) for c in (*setup, "--prepare", "--disc", disc)], env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8",
                          errors="replace") as first:
        timer = threading.Timer(1500, first.kill)
        timer.start()
        lines, reached = [], None
        for line in first.stdout:
            lines.append(line)
            if (reached := re.match(counted, line)) and int(reached[1]) >= 10:
                code, out = run(*setup, "--prepare", "--disc", disc, env=env)
                check(code == 3, "a second setup at the same time is refused", f"{code}: {out}")
                break
        timer.cancel()
        first.kill()
    check(bool(reached), "the setup gets to the compiler", "".join(lines[-60:]))
    if not reached:
        return

    def objects():
        return {p: p.stat().st_mtime_ns for p in base.glob("*/build/CMakeFiles/**/*.o*") if p.exists()}

    deadline, before = time.monotonic() + 60, None
    while time.monotonic() < deadline and before != (before := objects()):
        time.sleep(3)
    check(before == objects(), "closed by force, its compilers end too")

    # ... and on to the end
    code, out = run(*setup, "--prepare", "--disc", disc, env=env, timeout=2000)
    check(code == 0, "the next start finishes the game", out[-6000:])
    if code:
        return
    again = re.search(counted, out, re.M)
    check(not again or int(again[2]) < int(reached[2]), "without compiling again what was finished", f"{reached[0]} then {again and again[0]}")
    shown = [float(p) for p in re.findall(r"^progress ([\d.]+) ", out, re.M)]
    check(shown == sorted(shown) and shown[0] == 0 and shown[-1] == 1, "the bar goes from 0 to 1 and never back", str(shown))
    check("3 vector programs ready" in out, "the three vector programs of the boot program are compiled", out[-3000:])
    print("    " + next((line for line in out.splitlines() if "raphics card" in line and not line.startswith("progress")), "nothing was said about the graphics card"))
    builds = [p for p in base.iterdir() if re.fullmatch("[0-9a-f]{20}", p.name)]
    left = sorted(p.name for p in builds[0].iterdir())
    check(len(builds) == 1 and not {"src", "generated", "spare", "spent"} & set(left), "what only the compiler needed is gone", str(left))
    log = sorted((data / "logs").glob("setup-*.log"))[-1].read_text(encoding="utf-8")
    check(log.startswith("Made-up Game 1.0.0, setup, ") and "progress 1.00 Ready" in log and kit.STOPPED not in log, "the log of the setup", log[-2000:])

    # the finished game
    began_again = time.monotonic()
    code, out = run(*setup, "--prepare", "--disc", disc, env=env)
    check(code == 0 and "Using the finished game" in out and time.monotonic() - began_again < 60, "a finished game is not built again", out[-2000:])
    code, out = run(*setup, "--prepare", "--disc", disc.with_suffix(".bin"), env=env)
    plain = list(base.glob("SLES-00000-*.iso"))
    check(code == 0 and "Using the finished game" in out and len(plain) == 1 and plain[0].read_bytes() == disc.read_bytes(), "a raw image is made plain once, for the same game", out[-2000:])
    code, out = run(*setup, "--direct", "--disc", disc, "--api", "software", "--frames", "30", env=env, timeout=300)
    played = sorted((data / "logs").glob("game-*.log"))
    text = played[-1].read_text(encoding="utf-8", errors="replace") if played else ""
    check(code == 0 and "stopped after 30 frames" in text, "the game plays 30 pictures", out + text[-3000:])
    check("PS2_MADE_UP=one two" in text or "PS2_MADE_UP" in text, "with what its profile sets", text[:2000])
    check((data / "keys.ini").is_file() and not (data / "entries.txt").exists(), "the player's files lie in the player's folder", str([p.name for p in data.iterdir()]))

    # without the engine's source, the game still compiles vector programs that turn up while somebody plays
    live = dict(env, PS2_VU_PREPARE="boot", PS2_VU_LIVE=str(WORK / "new programs"), PS2_VU_LIVE_DRAIN="1", PS2_VU_LIVE_DELAY_MS="0", PS2_GS="cpu", PS2_VU_CXX=shutil.which(env.get("CXX", "clang++")))
    (WORK / "new programs").mkdir()
    runner = builds[0] / ("build/ps2run" + (".exe" if os.name == "nt" else ""))
    code, out = run(runner, builds[0] / "game/SLES_000.00", "--disc", disc, "--frames", "1", "--no-record", "--game-dir", WORK / "new programs", "--quick-dir", WORK / "new programs", env=live, timeout=600)
    compiled = sum(int(n) for n in re.findall(r" (\d+) new vector programs compiled in ", out))  # in one library or in several, as the compiler keeps up
    check(code == 0 and "3 vector programs to prepare" in out and compiled == 3, "the finished game can still compile new vector programs", out[-3000:])

    # an edition that is a loader: it starts a second program, whose vector programs are packed. The setup translates both and plays them. It is a second game to compile, so one system has to be enough
    if sys.platform == "linux":
        there = dict(env, MADE_UP_DATA=str(WORK / "other edition"))
        code, out = run(*setup, "--prepare", "--disc", image("packed", "SLUS_000.00", boot_elf, SECOND_dot_ELF=packed_program()), env=there, timeout=2000)
        check(code == 0 and "3 vector programs ready" in out, "packed vector programs are found by playing unseen", out[-6000:])
        check(re.search(r"^progress [\d.]+ Playing the game unseen, picture \d+ of 120", out, re.M), "the bar says so", out[-3000:])
        found = list((WORK / "other edition").rglob("prepare-drive-1.log"))
        text = found[0].read_text(encoding="utf-8", errors="replace") if found else ""
        check("as program prog_SECOND_ELF" in text and "no translated code" not in text, "the second program is started, and it was translated before", text[-3000:])

    program = builds[0] / "game/SLES_000.00"
    whole = program.read_bytes()
    program.write_bytes(whole[:-1] + b"!")
    code, out = run(*setup, "--direct", "--disc", disc, env=env)
    check(code == 1 and "files were changed" in out, "a damaged file is noticed", out)
    program.write_bytes(whole)
    print(f"{time.monotonic() - began:.0f} s")
    shutil.rmtree(WORK, ignore_errors=True)


if __name__ == "__main__":
    main()
    print(f"whole setup: {failed} failed")
    sys.exit(1 if failed else 0)
