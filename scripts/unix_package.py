"""The packages of a game for Linux and macOS, made by scripts/start_program.py. parts: the files of the package by name, start/start_unix.py among them.

Linux: a tar.gz, which can be made on every system, and with --appimage an AppImage. macOS: an app, signed for this computer only ("ad hoc"), as a ZIP
and as a disk image."""
import gzip
import io
import os
from pathlib import Path
import plistlib
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
import zipfile

SCRIPTS = Path(__file__).resolve().parent
# Releases with a number: the files of "continuous" are replaced now and then, and then the sums no longer fit.
APPIMAGE = "https://github.com/AppImage/"
TOOL = (APPIMAGE + "appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage", "ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0")
RUNTIME = (APPIMAGE + "type2-runtime/releases/download/20251108/runtime-x86_64", "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d")
EXECUTABLE = ("AppRun",)


def text(name):
    return (SCRIPTS / name).read_bytes().replace(b"\r\n", b"\n")


def entry(title, icon):
    """The desktop entry. Its second action is the way to the start window when that is switched off."""
    name = title.replace("\\", "\\\\")
    return (f"[Desktop Entry]\nType=Application\nName={name}\nExec=AppRun\nIcon={icon}\nCategories=Game;\nTerminal=false\nActions=settings;\n\n"
            "[Desktop Action settings]\nName=Settings\nExec=AppRun --settings\n").encode()


def linux_files(parts, start, icon):
    """(name, bytes) of everything in the package; a link is (name, its target as text)"""
    files = [("AppRun", text("AppRun")), *((f"support/{name}", data) for name, data in sorted(parts.items()))]
    files.append((f"{start['id']}.desktop", entry(start["title"], start["id"])))
    if icon:
        files += [(f"{start['id']}.png", icon), (".DirIcon", f"{start['id']}.png")]
    return files


def tarball(files, folder):
    """The same bytes for the same files, on every system"""
    plain, packed = io.BytesIO(), io.BytesIO()
    with tarfile.open(fileobj=plain, mode="w", format=tarfile.PAX_FORMAT) as archive:
        for name, data in files:
            one = tarfile.TarInfo(f"{folder}/{name}")
            one.mode = 0o755 if name in EXECUTABLE else 0o644
            if isinstance(data, str):
                one.type, one.linkname, data = tarfile.SYMTYPE, data, b""
            one.size = len(data)
            archive.addfile(one, io.BytesIO(data))
    with gzip.GzipFile(fileobj=packed, mode="wb", mtime=0) as file:
        file.write(plain.getvalue())
    return packed.getvalue()


def write(files, folder):
    for name, data in files:
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        if isinstance(data, str):
            (folder / name).symlink_to(data)
        else:
            (folder / name).write_bytes(data)
            (folder / name).chmod(0o755 if name in EXECUTABLE else 0o644)


def appimage(files, out, name):
    """With the tool and the runtime of the AppImage project, downloaded once. The tool refuses every path with a letter outside ASCII, whatever the locale
    is, so it works in a plain folder of its own."""
    sys.path.insert(0, str(SCRIPTS))
    import libraries
    tool, runtime = (libraries.fetch(*what, out / "downloads", lambda mb: None) for what in (TOOL, RUNTIME))
    image = out / f"{name}-Linux-x64.AppImage"
    with tempfile.TemporaryDirectory(prefix="appimage-", dir=None if tempfile.gettempdir().isascii() else "/tmp") as plain:
        plain = Path(plain)
        shutil.copyfile(tool, plain / "tool")
        shutil.copyfile(runtime, plain / "runtime")
        (plain / "tool").chmod(0o755)
        write(files, plain / "AppDir")
        # the runtime can also run without FUSE, unpacked into a temporary folder; the tool is an AppImage itself
        subprocess.run([plain / "tool", "--no-appstream", "--runtime-file", plain / "runtime", plain / "AppDir", plain / "made"], check=True, cwd=plain,
                       env={**os.environ, "ARCH": "x86_64", "APPIMAGE_EXTRACT_AND_RUN": "1"})
        image.unlink(missing_ok=True)
        shutil.move(plain / "made", image)
    return image


def linux(parts, start, icon, out, image):
    name = start["folder"]
    files, made = linux_files(parts, start, icon), [out / f"{name}-Linux-x64.tar.gz"]
    made[0].write_bytes(tarball(files, f"{name}-Linux-x64"))
    if image:
        made.append(appimage(files, out, name))
    return made


def macos(parts, start, icon, out, number):
    """On a Mac with Apple's command line tools"""
    def run(*command):
        subprocess.run([str(c) for c in command], check=True)

    name = start["folder"]
    folder = out / "app"
    shutil.rmtree(folder, ignore_errors=True)
    app = folder / f"{name}.app"
    contents, program = app / "Contents", app / "Contents/MacOS" / name
    program.parent.mkdir(parents=True)
    write([("AppRun", text("AppRun")), *parts.items(), *([("icon.icns", icon)] if icon else [])], contents / "Resources")
    run("clang", "-arch", "arm64", "-mmacosx-version-min=15.0", "-Wall", "-Werror", SCRIPTS / "MacLauncher.c", "-o", program)
    about = {"CFBundleName": start["title"], "CFBundleExecutable": name, "CFBundleIdentifier": start["id"], "CFBundlePackageType": "APPL", "CFBundleShortVersionString": number,
             "CFBundleVersion": number, "LSMinimumSystemVersion": "15.0", "NSHighResolutionCapable": True}
    (contents / "Info.plist").write_bytes(plistlib.dumps({**about, **({"CFBundleIconFile": "icon"} if icon else {})}))
    run("codesign", "--force", "--sign", "-", app)
    run("codesign", "--verify", "--strict", app)
    bundle, image = out / f"{name}-macOS-arm64.zip", out / f"{name}-macOS-arm64.dmg"
    with zipfile.ZipFile(bundle, "w", zipfile.ZIP_DEFLATED) as archive:
        for file in sorted(app.rglob("*")):
            if file.is_file():
                archive.write(file, file.relative_to(folder))
    for left in (2, 1, 0):  # hdiutil now and then fails once with "Resource busy"
        try:
            run("hdiutil", "create", "-quiet", "-ov", "-volname", name, "-srcfolder", folder, "-format", "UDZO", image)
            break
        except subprocess.CalledProcessError:
            if not left:
                raise
            time.sleep(5)
    return [app, bundle, image]
