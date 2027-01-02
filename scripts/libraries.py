"""The libraries that the engine is built with: downloaded once, compared with the known SHA-256, unpacked in one step. For a setup on a player's computer,
which has no bash for the scripts fetch_*.sh. Both hold the same versions and sums; tests/setup_libraries.py compares them.

A download that breaks off goes on where it was. A file that the player saved by hand into the folder of the downloads counts too."""
import hashlib
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import time
import zipfile

import together

WGPU = "https://github.com/gfx-rs/wgpu-native/releases/download/v29.0.1.1/wgpu-{}-release.zip"
WGPU_SUMS = {
    "linux-x86_64": "95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a",
    "linux-aarch64": "015fcdf1dbae82e614a783cc38017e5399ae0927a889fe9b69c9b664bc61b47a",
    "macos-aarch64": "a5797a37b1adf720bcd5dcffb291edbbd5b7b14be0a3874c28e6393a655a7a3e",
    "macos-x86_64": "8e2f7378548ddd0e2cf21e7d864dda46e953f0af724855a33778b85ead206d41",
    "windows-x86_64-gnu": "d471e3614733c1d4ddd61bfd19868356477d0d37bf531bf8c6cb64a7f579bd2a",
}
SDL2 = ("https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-mingw.zip", "f15cff5fca62ec9381a016ef1d42a95c638cd72d2f226ba5781c76fe43dbd1ac")
DXC = ("https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.9.2609/dxc_2026_09_29.zip", "ad31b1fc8443175d204f77a611fdb3ef2ec42759bdc2f1167368de24a4a7e7f1")


def place():
    system = {"win32": "windows", "darwin": "macos"}.get(sys.platform, "linux")
    machine = {"arm64": "aarch64", "amd64": "x86_64"}.get(platform.machine().lower(), platform.machine().lower())
    return f"{system}-{machine}" + ("-gnu" if system == "windows" else "")


def wanted():
    """(folder in third_party, words for the player, address, SHA-256) of everything that this computer needs"""
    here = place()
    if here not in WGPU_SUMS:
        raise RuntimeError(f"There is no graphics library for this kind of computer ({here})")
    found = [("wgpu-native", "the graphics library", WGPU.format(here), WGPU_SUMS[here])]
    if sys.platform == "win32":
        found += [("sdl2", "the library for windows, sound and controllers", *SDL2), ("dxc", "the shader compiler for Direct3D 12", *DXC)]
    return found


def sum_of(path):
    value = hashlib.sha256()
    with path.open("rb") as file:
        while block := file.read(1 << 20):
            value.update(block)
    return value.hexdigest()


def fetch(url, expected, downloads, say):
    """The checked file. say(megabytes) is called about once a second while it comes in."""
    downloads.mkdir(parents=True, exist_ok=True)
    name = url.rsplit("/", 1)[1]
    target, part = downloads / name, downloads / (name + ".part")
    if target.is_file():
        if sum_of(target) == expected:
            return target
        target.unlink()
    curl, error = shutil.which("curl"), ""
    if not curl and sys.platform == "linux":
        import linux_tools  # has a download without it
        came = 0

        def arrived(count):
            nonlocal came
            came += count
            say(came >> 20)
        linux_tools.download(url, expected, target, arrived)
        return target
    if not curl:
        raise RuntimeError("This system lacks curl, which the setup needs for its downloads")
    for attempt in range(5):
        if attempt:
            time.sleep(min(2 ** attempt, 8))
        # inside the folder and with a plain name: some versions of curl on Windows cannot open a path with letters outside the system's code page
        with together.started([curl, "-fLsS", "--connect-timeout", "30", "--speed-limit", "1000", "--speed-time", "60", "-C", "-", "-o", part.name, url],
                              cwd=downloads, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace") as running:
            while True:
                try:
                    running.wait(1)
                    break
                except subprocess.TimeoutExpired:
                    say((part.stat().st_size if part.exists() else 0) >> 20)
            error = (running.stdout.read().strip().splitlines() or [f"curl ended with code {running.returncode}"])[-1]
        if part.is_file() and sum_of(part) == expected:  # also when the server says that nothing is left to send
            part.replace(target)
            return target
        if running.returncode in (0, 22, 33) and part.exists():  # complete, but damaged; or the server cannot go on where it was
            error = "a file arrived damaged" if not running.returncode else error
            part.unlink()
    raise RuntimeError(f"{name} could not be downloaded from {url.split('/')[2]} ({error}). Check the internet connection and start again; the setup goes on where it was")


def unpack(name, archive, out):
    with zipfile.ZipFile(archive) as files:
        if name == "dxc":  # two files of many, and the licences
            out.mkdir()
            for entry in files.namelist():
                inner = entry.replace("\\", "/").split("/")
                if inner[-1] in ("dxcompiler.dll", "dxil.dll") and "x64" in inner or inner[-1].startswith(("LICENSE", "LICENCE")):
                    (out / inner[-1]).write_bytes(files.read(entry))
            return
        files.extractall(out)
    if name == "sdl2":  # the part for 64-bit Windows is the library; its DLL, headers and licence are all in there
        whole = out.with_name(out.name + "-all")
        out.rename(whole)
        next(whole.glob("SDL2-*/x86_64-w64-mingw32")).rename(out)
        shutil.rmtree(whole)


def provide(folder, downloads, say, libraries=None):
    """Everything in `folder`, the engine's third_party. What is there stays; a library gets its name only when it is whole. say(part from 0 to 1, words)"""
    libraries = wanted() if libraries is None else libraries
    folder.mkdir(parents=True, exist_ok=True)
    for number, (name, words, url, expected) in enumerate(libraries):
        if (folder / name).is_dir():
            continue
        part = number / len(libraries)
        say(part, f"Downloading {words}")
        archive = fetch(url, expected, downloads, lambda mb: say(part, f"Downloading {words}, {mb} MB"))
        fresh = folder / f".{name}-new"
        for rest in (fresh, fresh.with_name(fresh.name + "-all")):  # of a setup that was closed
            shutil.rmtree(rest, ignore_errors=True)
        unpack(name, archive, fresh)
        fresh.rename(folder / name)
