"""The pointer is hidden over the game, and the screen stays awake while the game is in sight and only then. Seen from outside the program.

    python tests/pointer_and_sleep.py <ps2audiomenutest>

The player's window (host/window.cpp) starts as a window and in full screen. At the start, after another program came to the front and went, after F11 twice,
with the menu F1 open, left alone and closed, minimized and back again, this test asks the system itself: on Windows GetCursorInfo and `powercfg /requests`, on X11 the
picture of the pointer and whether the server's own screen saver, set to one second, comes on. In the menu the pointer has to be there, so the
test can see one. Linux needs Xvfb and openbox, Windows an administrator for powercfg."""
import ctypes
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

WINDOWS = os.name == "nt"
program = os.path.abspath(sys.argv[1])
failed = 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else more, flush=True)


def until(question, wanted, seconds):
    """Asks until the answer is the wanted one, at most this long; the last answer"""
    end = time.monotonic() + seconds
    while (answer := question()) != wanted and time.monotonic() < end:
        time.sleep(0.05)
    return answer


class X11:
    """One X server of its own with a window manager"""

    def __init__(self):
        read, write = os.pipe()
        self.server = subprocess.Popen(["Xvfb", "-displayfd", str(write), "-screen", "0", "1600x900x24", "-nolisten", "tcp"], pass_fds=(write,), stderr=subprocess.DEVNULL)
        os.close(write)
        with os.fdopen(read) as pipe:
            self.name = ":" + pipe.readline().strip()
        self.env = {"DISPLAY": self.name, "SDL_VIDEODRIVER": "x11"}
        ready = tempfile.mkdtemp()
        self.manager = subprocess.Popen(["openbox", "--sm-disable", "--startup", f"touch {ready}/ready"], env=dict(os.environ, DISPLAY=self.name), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        until(lambda: os.path.exists(f"{ready}/ready"), True, 20)
        shutil.rmtree(ready)
        self.x, self.fixes, self.saver = (ctypes.CDLL(name) for name in ("libX11.so.6", "libXfixes.so.3", "libXss.so.1"))
        self.x.XOpenDisplay.restype = ctypes.c_void_p
        self.x.XDefaultRootWindow.restype = ctypes.c_ulong
        self.d = ctypes.c_void_p(self.x.XOpenDisplay(self.name.encode()))
        self.root = ctypes.c_ulong(self.x.XDefaultRootWindow(self.d))
        for lib, query in ((self.fixes, "XFixesQueryExtension"), (self.saver, "XScreenSaverQueryExtension")):
            assert getattr(lib, query)(self.d, ctypes.byref(ctypes.c_int()), ctypes.byref(ctypes.c_int())), query

    def to_the_middle(self):
        self.x.XWarpPointer(self.d, ctypes.c_ulong(0), self.root, 0, 0, 0, 0, 790, 440)
        self.x.XWarpPointer(self.d, ctypes.c_ulong(0), self.root, 0, 0, 0, 0, 800, 450)
        self.x.XSync(self.d, 0)

    def pointer(self):
        class Image(ctypes.Structure):
            _fields_ = [("x", ctypes.c_short), ("y", ctypes.c_short), ("width", ctypes.c_ushort), ("height", ctypes.c_ushort), ("xhot", ctypes.c_ushort), ("yhot", ctypes.c_ushort),
                        ("serial", ctypes.c_ulong), ("pixels", ctypes.POINTER(ctypes.c_ulong)), ("atom", ctypes.c_ulong), ("name", ctypes.c_char_p)]

        self.fixes.XFixesGetCursorImage.restype = ctypes.POINTER(Image)
        image = self.fixes.XFixesGetCursorImage(self.d)
        seen = any(image.contents.pixels[i] >> 24 & 255 for i in range(image.contents.width * image.contents.height))
        self.x.XFree(image)
        return seen

    def awake(self, wanted):
        """Nobody touches anything: does the screen saver of one second come on?"""
        class Info(ctypes.Structure):
            _fields_ = [("window", ctypes.c_ulong), ("state", ctypes.c_int), ("kind", ctypes.c_int), ("til_or_since", ctypes.c_ulong), ("idle", ctypes.c_ulong), ("events", ctypes.c_ulong)]

        def on():
            info = Info()
            self.saver.XScreenSaverQueryInfo(self.d, self.root, ctypes.byref(info))
            return info.state == 1

        self.x.XSetScreenSaver(self.d, 1, 0, 0, 1)
        self.x.XForceScreenSaver(self.d, 0)
        self.x.XSync(self.d, 0)
        came = until(on, True, 3 if wanted else 20)
        self.x.XSetScreenSaver(self.d, 0, 0, 0, 1)
        self.x.XForceScreenSaver(self.d, 0)
        self.x.XSync(self.d, 0)
        return not came

    def close(self):
        for p in (self.manager, self.server):
            p.terminate()
            p.wait(20)


class Windows:
    env = {}

    def to_the_middle(self):
        u = ctypes.windll.user32
        x, y = u.GetSystemMetrics(0) // 2, u.GetSystemMetrics(1) // 2
        u.SetCursorPos(x - 10, y - 10)
        u.SetCursorPos(x, y)

    def pointer(self):
        class Info(ctypes.Structure):
            _fields_ = [("size", ctypes.c_uint32), ("flags", ctypes.c_uint32), ("cursor", ctypes.c_void_p), ("x", ctypes.c_long), ("y", ctypes.c_long)]

        info = Info(size=ctypes.sizeof(Info))
        if not ctypes.windll.user32.GetCursorInfo(ctypes.byref(info)):
            return f"GetCursorInfo: error {ctypes.GetLastError()}"
        return bool(info.flags & 1 and info.cursor)  # CURSOR_SHOWING

    def awake(self, wanted):
        def asked():
            done = subprocess.run(["powercfg", "/requests"], stdin=subprocess.DEVNULL, capture_output=True)
            text = (done.stdout + done.stderr).decode("mbcs", "replace").replace("\r", "")
            part = re.search(r"^DISPLAY:\n(.*?)^\w+:\n", text, re.M | re.S)
            return os.path.basename(program).lower() in part[1].lower() if not done.returncode and part else f"powercfg: {text[-300:]}"

        return until(asked, wanted, 20)

    def close(self):
        pass


class Game:
    """The player's window with commands; "hold:<name>" waits until told to go on"""

    def __init__(self, system, mode, commands):
        self.folder = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2_", "SDL_", "WAYLAND_", "DBUS_"))}
        env.update(system.env, SDL_AUDIODRIVER="dummy", PS2_PAD_NO_HARDWARE="1", PS2_TEST_MENU_REST="9000", PS2_KEYS=os.path.join(self.folder.name, "keys.ini"), HOME=self.folder.name)
        self.log = []
        self.process = subprocess.Popen([program, mode, *commands], env=env, cwd=self.folder.name, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, errors="replace")
        self.reader = threading.Thread(target=lambda: self.log.extend(iter(self.process.stderr.readline, "")), daemon=True)
        self.reader.start()

    def reaches(self, name):
        return until(lambda: f"> hold:{name}\n" in self.log or self.process.poll() is not None, True, 60) and self.process.poll() is None

    def go_on(self, name):
        Path(self.folder.name, name).touch()

    def end(self):
        try:
            code = self.process.wait(60)
        except subprocess.TimeoutExpired:
            self.process.kill()
            code = "killed"
        self.reader.join(10)
        self.folder.cleanup()
        return code


# name, commands before it, what is seen: the pointer and whether the screen is kept awake (None: not asked there)
STEPS = [("start", [], False, True), ("covered", [], None, None), ("front", ["focus"], False, None), ("other-size", ["key:F11"], False, True), ("same-size", ["key:F11"], False, None),
         ("menu", ["key:F1"], True, True), ("waiting", [], None, False), ("closed", ["key:Escape"], False, True), ("minimized", ["minimize"], None, False), ("back", ["restore"], False, True)]
WORDS = {"start": "at the start", "covered": "", "front": "after another program was in front", "other-size": "after F11", "same-size": "after F11 again", "menu": "in the menu F1", "waiting": "in the menu, left alone for nine seconds",
         "closed": "after the menu", "minimized": "minimized", "back": "after that"}


def walk(mode):
    """What was seen, as (ok, what, more)"""
    system, said = Windows() if WINDOWS else X11(), []
    name = "in a window" if mode == "window" else "in full screen"
    try:
        game = Game(system, mode, [c for step, before, _, _ in STEPS for c in (*before, f"hold:{step}")])
        for step, _, pointer, awake in STEPS:
            if not game.reaches(step):
                said.append((False, f"{name}: the program comes to '{step}'", "".join(game.log)[-1500:]))
                break
            if step == "covered":  # as with Alt+Tab: a second program opens its window in front, and ends
                other = Game(system, "window", ["hold:there"])
                there = other.reaches("there")
                time.sleep(1)
                other.go_on("there")
                code = other.end()
                said.append((there and code == 0, f"{name}: another program comes to the front and goes", f"exit code {code}: " + "".join(other.log)[-600:]))
            time.sleep(0.5)
            system.to_the_middle()
            if pointer is not None:
                seen = until(system.pointer, pointer, 5)
                said.append((seen is pointer, f"{name}, {WORDS[step]}: the pointer is {'there' if pointer else 'hidden'}", str(seen)))
            if awake is not None:
                seen = system.awake(awake)
                said.append((seen is awake, f"{name}, {WORDS[step]}: the screen {'stays awake' if awake else 'may sleep'}", str(seen)))
            game.go_on(step)
        code = game.end()
        said.append((code == 0, f"{name}: the program ends", f"exit code {code}: " + "".join(game.log)[-600:]))
        focus = re.findall(r"^focus (\w+)", "".join(game.log), re.M)
        print(f"note: {name}, in front again after the other program: {' '.join(focus) or '?'}")
        seen = system.awake(False)
        said.append((seen is False, f"{name}, after the end: the screen may sleep", str(seen)))
    finally:
        system.close()
    return said


if __name__ == "__main__":
    missing = [] if WINDOWS else [tool for tool in ("Xvfb", "openbox") if not shutil.which(tool)]
    if missing:
        print("SKIP: no", " and no ".join(missing))
        sys.exit(77)
    with ThreadPoolExecutor(1 if WINDOWS else 2) as pool:  # Windows has one pointer
        for part in pool.map(walk, ("window", "fullscreen")):
            for one in part:
                check(*one)
    print(f"pointer and sleep: {failed} failed")
    sys.exit(1 if failed else 0)
