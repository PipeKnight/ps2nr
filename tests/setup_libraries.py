"""The libraries of the engine as a player's setup gets them: scripts/libraries.py. A server on this computer sends made-up archives, breaks off and sends
damaged ones."""
import hashlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import io
from pathlib import Path
import re
import sys
import tempfile
import threading
from unittest import mock
import zipfile

SCRIPTS = Path(__file__).resolve().parents[1] / "scripts"
sys.path.insert(0, str(SCRIPTS))
import libraries  # noqa: E402

failed = 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else f"\n{more}")


# the same versions and sums as the scripts for developers
texts = {name: (SCRIPTS / f"fetch_{name}.sh").read_text(encoding="utf-8") for name in ("wgpu", "sdl2", "dxc")}
sums = dict(re.findall(r"^\s*([a-z]+-[a-z0-9_]+(?:-gnu)?)\)\s+sha256=([0-9a-f]{64})", texts["wgpu"], re.M))
check(sums == libraries.WGPU_SUMS and f"/{re.search(r'^pinned=(.+)$', texts['wgpu'], re.M)[1]}/" in libraries.WGPU, "wgpu-native: as in fetch_wgpu.sh", str(sums))
check(f"SDL2-devel-{re.search(r'^pinned=(.+)$', texts['sdl2'], re.M)[1]}-mingw.zip" in libraries.SDL2[0] and libraries.SDL2[1] in texts["sdl2"], "SDL2: as in fetch_sdl2.sh")
check(all(part in texts["dxc"] for part in (*libraries.DXC[0].split("/")[-2:], libraries.DXC[1])), "DXC: as in fetch_dxc.sh")
check(libraries.wanted()[0][0] == "wgpu-native" and len(libraries.wanted()) == (3 if sys.platform == "win32" else 1), "what this computer needs")


def archive(files):
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w") as z:
        for name, text in files.items():
            z.writestr(name, text)
    return out.getvalue()


FILES = {
    "/wgpu.zip": archive({"lib/libwgpu_native.a": "x" * 200000, "include/webgpu/webgpu.h": "header"}),
    "/sdl2.zip": archive({"SDL2-9.9/x86_64-w64-mingw32/bin/SDL2.dll": "dll", "SDL2-9.9/x86_64-w64-mingw32/lib/libSDL2.dll.a": "lib", "SDL2-9.9/i686-w64-mingw32/bin/SDL2.dll": "32"}),
    "/dxc.zip": archive({"bin\\x64\\dxcompiler.dll": "a", "bin/x64/dxil.dll": "b", "bin/arm64/dxil.dll": "other", "LICENSE-MIT.txt": "words", "inc/d.h": "no"}),
}
asked, breaks, spoils = [], set(), set()


class Server(BaseHTTPRequestHandler):
    def do_GET(self):
        data, begin = FILES.get(self.path), 0
        asked.append((self.path, self.headers.get("Range")))
        if data is None:
            self.send_error(404)
            return
        if self.path in spoils:
            spoils.discard(self.path)
            data = b"?" * len(data)
        if wanted := re.fullmatch(r"bytes=(\d+)-", self.headers.get("Range") or ""):
            begin = int(wanted[1])
            if begin >= len(data):
                self.send_error(416)
                return
            self.send_response(206)
            self.send_header("Content-Range", f"bytes {begin}-{len(data) - 1}/{len(data)}")
        else:
            self.send_response(200)
        self.send_header("Content-Length", str(len(data) - begin))
        self.end_headers()
        if self.path in breaks:
            breaks.discard(self.path)
            self.wfile.write(data[begin:begin + 70000])
            self.close_connection = True
            return
        self.wfile.write(data[begin:])

    def log_message(self, *_):
        pass


server = ThreadingHTTPServer(("127.0.0.1", 0), Server)
threading.Thread(target=server.serve_forever, daemon=True).start()
address = f"http://127.0.0.1:{server.server_port}"
made_up = [(name, f"the part {name}", address + path, hashlib.sha256(FILES[path]).hexdigest()) for name, path in (("wgpu-native", "/wgpu.zip"), ("sdl2", "/sdl2.zip"), ("dxc", "/dxc.zip"))]

with tempfile.TemporaryDirectory(prefix="libraries ü [1] ", ignore_cleanup_errors=True) as temp, mock.patch.object(libraries.time, "sleep", lambda _: None):
    third, downloads = Path(temp, "third party"), Path(temp, "downloads")
    (third / ".dxc-new").mkdir(parents=True)  # a setup that was closed while it unpacked
    (third / ".dxc-new/rest").write_text("half")
    said = []
    breaks.add("/wgpu.zip")
    spoils.add("/sdl2.zip")
    libraries.provide(third, downloads, lambda part, text: said.append((part, text)), made_up)
    files = {p.relative_to(third).as_posix(): p.stat().st_size for p in third.rglob("*") if p.is_file()}
    check(files == {"wgpu-native/lib/libwgpu_native.a": 200000, "wgpu-native/include/webgpu/webgpu.h": 6, "sdl2/bin/SDL2.dll": 3, "sdl2/lib/libSDL2.dll.a": 3,
                    "dxc/dxcompiler.dll": 1, "dxc/dxil.dll": 1, "dxc/LICENSE-MIT.txt": 5}, "three archives, each in its own form", str(files))
    check((third / "dxc/dxil.dll").read_text() == "b", "the right one of two files with the same name")
    check([r for p, r in asked if p == "/wgpu.zip"] == [None, "bytes=70000-"], "a download that breaks off goes on where it was", str(asked))
    check([r for p, r in asked if p == "/sdl2.zip"] == [None, None], "a damaged one is loaded again", str(asked))
    check([p for p, _ in said] == sorted(p for p, _ in said) and said[0] == (0, "Downloading the part wgpu-native"), "the progress", str(said))
    count = len(asked)
    libraries.provide(third, downloads, lambda *_: None, made_up)
    check(len(asked) == count, "what is there is not loaded again")
    for name in ("sdl2", "dxc"):
        for file in sorted((third / name).rglob("*"), reverse=True):
            file.unlink() if file.is_file() else file.rmdir()
        (third / name).rmdir()
    (downloads / "dxc.zip").write_bytes(b"not it")
    libraries.provide(third, downloads, lambda *_: None, made_up)
    check(asked[count:] == [("/dxc.zip", None)] and (third / "sdl2/bin/SDL2.dll").is_file(), "a file in the folder of the downloads counts, if it is the right one", str(asked[count:]))
    try:
        libraries.fetch(address + "/none.zip", "0" * 64, downloads, lambda _: None)
        words = ""
    except RuntimeError as error:
        words = str(error)
    check("none.zip could not be downloaded from 127.0.0.1" in words and "404" in words and not (downloads / "none.zip").exists(), "a download that fails says why", words)
server.shutdown()
print(f"libraries: {failed} failed")
sys.exit(1 if failed else 0)
