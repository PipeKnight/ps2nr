"""Questions to the player on Linux and macOS, with what the desktop brings along: zenity, kdialog or osascript, and in a terminal without a desktop plain
lines. Python's own windows (tkinter) are missing on many systems, SteamOS among them, so nothing here needs them.

    screen = dialogs.here("Some Game Recomp")      None: there is no way to ask anybody
    screen.pick(text, rows, at)                    the number of a row, or None when the player closed it
    screen.file(text, kinds), screen.folder(text, at)
    screen.tell(text)
    bar = screen.progress(); bar.show(0.25, "Compiling"); bar.closed(); bar.close()"""
import html
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys


def clean():
    """Steam puts its overlay and its own libraries into every program it starts. The desktop's dialogs can fail with them. And zenity takes no letter outside
    ASCII, in a folder's name for example, when the system's locale has none."""
    env = {k: v for k, v in os.environ.items() if k not in ("LD_PRELOAD", "LD_LIBRARY_PATH")}
    chosen = env.get("LC_ALL") or env.get("LC_CTYPE") or env.get("LANG") or "C"
    if sys.platform != "darwin" and not re.search("utf-?8", chosen, re.I):
        env["LC_ALL"] = "C.UTF-8"
    return env


class Unshown(RuntimeError):
    """The desktop did not show the question"""


class NoBar:
    def show(self, part, text):
        pass

    def closed(self):
        return False

    def close(self):
        pass


class Screen:
    program = ""

    def __init__(self, title):
        self.title = title

    def ask(self, *options):
        """The answer, or None when the player closed it"""
        done = subprocess.run([self.program, *map(str, options)], stdin=subprocess.DEVNULL, capture_output=True, text=True, encoding="utf-8", errors="replace", env=clean())
        if done.returncode == 0:
            return done.stdout.rstrip("\r\n")
        if done.returncode == 1 and self.cancelled(done.stderr):
            return None
        raise Unshown(f"{self.program} could not show a question: {(done.stderr.strip().splitlines() or ['code %d' % done.returncode])[-1]}")

    def cancelled(self, said):
        return "cannot open display" not in said.lower() and "could not connect to display" not in said.lower()

    def progress(self):
        return NoBar()


class Zenity(Screen):
    program = "zenity"

    def pick(self, text, rows, at=0):
        # its texts are markup, the cells of a list are not
        said = self.ask("--list", f"--title={self.title}", f"--text={html.escape(text, quote=False)}", "--width=720", "--height=480", "--hide-header", "--column=number", "--column=choice",
                        "--hide-column=1", "--print-column=1", *(cell for number, row in enumerate(rows) for cell in (number, row)))
        if said is None:
            return None
        return int(said.split("|")[0]) if said else self.pick(text, rows, at)  # OK without a chosen row

    def file(self, text, kinds):
        both = " ".join(f"*.{k} *.{k.upper()}" for k in kinds)
        return self.ask("--file-selection", f"--title={text}", f"--file-filter=PS2 disc image | {both}", "--file-filter=All files | *")

    def folder(self, text, at):
        return self.ask("--file-selection", "--directory", f"--title={text}", f"--filename={at}/")

    def tell(self, text):
        self.ask("--info", f"--title={self.title}", "--no-markup", "--width=480", f"--text={text}")

    def progress(self):
        return ZenityBar(self)


class ZenityBar:
    def __init__(self, screen):
        self.window = subprocess.Popen([screen.program, "--progress", f"--title={screen.title}", "--text=", "--width=480", "--percentage=0"], stdin=subprocess.PIPE,
                                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, text=True, encoding="utf-8", env=clean())

    def show(self, part, text):
        try:
            self.window.stdin.write(f"{min(int(part * 100), 99)}\n# {html.escape(text, quote=False)}\n")
            self.window.stdin.flush()
        except OSError:
            pass  # closed by the player, which closed() says

    def closed(self):
        return self.window.poll() is not None

    def close(self):
        if not self.closed():
            self.window.terminate()
        self.window.wait()
        try:
            self.window.stdin.close()
        except OSError:
            pass


class KDialog(Screen):
    program = "kdialog"

    def pick(self, text, rows, at=0):
        said = self.ask("--title", self.title, "--geometry", "720x480", "--default", rows[at], "--menu", text, *(cell for number, row in enumerate(rows) for cell in (number, row)))
        return int(said) if said else None

    def file(self, text, kinds):
        return self.ask("--title", text, "--getopenfilename", Path.home(), f"PS2 disc image ({' '.join(f'*.{k} *.{k.upper()}' for k in kinds)})")

    def folder(self, text, at):
        return self.ask("--title", text, "--getexistingdirectory", at)

    def tell(self, text):
        self.ask("--title", self.title, "--msgbox", text)

    def progress(self):
        bus = next(filter(None, map(shutil.which, ("qdbus6", "qdbus-qt6", "qdbus", "qdbus-qt5"))), None)
        said = self.ask("--title", self.title, "--progressbar", "Setting up the game", "100") if bus else ""
        if said and len(said.split()) == 2:
            return KDialogBar(bus, said.split())
        self.ask("--title", self.title, "--passivepopup", "The game is being set up. That can take half an hour. It starts by itself afterwards.", "20")
        return NoBar()


class KDialogBar:
    def __init__(self, bus, name):
        self.bus, self.name = bus, name
        self.send("showCancelButton", "true")

    def send(self, *words):
        return subprocess.run([self.bus, *self.name, *words], stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace", env=clean())

    def show(self, part, text):
        self.send("Set", "", "value", str(min(int(part * 100), 99)))
        self.send("setLabelText", text)

    def closed(self):
        said = self.send("wasCancelled")
        return said.returncode != 0 or said.stdout.strip() == "true"

    def close(self):
        self.send("close")


class Mac(Screen):
    """Apple's own dialogs. The words go to the script as arguments, never into its text, so no name of a file can change what it does."""
    program = "osascript"
    PICK = ('on run argv', 'set rows to items 4 thru -1 of argv', 'set picked to choose from list rows with title (item 1 of argv) with prompt (item 2 of argv) default items {item 3 of argv} '
            'OK button name "Choose" cancel button name "Close"', 'if picked is false then error number -128', 'return item 1 of picked', 'end run')
    FILE = ('on run argv', 'return POSIX path of (choose file with prompt (item 1 of argv))', 'end run')
    FOLDER = ('on run argv', 'return POSIX path of (choose folder with prompt (item 1 of argv) default location (POSIX file (item 2 of argv)))', 'end run')
    TELL = ('on run argv', 'display dialog (item 2 of argv) with title (item 1 of argv) buttons {"OK"} default button 1', 'end run')
    KEYS = ('use framework "AppKit"', "return (current application's NSEvent's modifierFlags()) as integer")

    def script(self, lines, *words):
        return self.ask(*(part for line in lines for part in ("-e", line)), *words)

    def cancelled(self, said):
        return "-128" in said

    def pick(self, text, rows, at=0):
        said = self.script(self.PICK, self.title, text, rows[at], *rows)
        return None if said is None else rows.index(said)

    def file(self, text, kinds):  # every file: for a kind like .iso it is not sure which ones the dialog would let through
        return self.script(self.FILE, text)

    def folder(self, text, at):
        return (self.script(self.FOLDER, text, at) or "").rstrip("/") or None

    def tell(self, text):
        self.script(self.TELL, self.title, text)

    def held(self):
        """Whether Shift or Option is down"""
        try:
            return bool(int(self.script(self.KEYS) or 0) & (1 << 17 | 1 << 19))
        except (Unshown, ValueError):
            return False

    def progress(self):
        return MacBar()


class MacBar:
    """No dialog of macOS can show a bar that moves. So a window of the Terminal follows what the setup says, and may be closed at any time."""

    def __init__(self):
        import tempfile
        self.folder = Path(tempfile.mkdtemp(prefix="game-setup-"))
        self.said, script = self.folder / "said.txt", self.folder / "Setting up the game.command"
        self.said.write_text("The game is being set up. It starts by itself afterwards. You can close this window.\n", encoding="utf-8")
        script.write_text(f"""#!/bin/sh
cd "$(dirname "$0")" || exit 1
tail -n +1 -f said.txt &
while [ -e said.txt ] && kill -0 {os.getpid()} 2>/dev/null; do sleep 1; done
kill $! 2>/dev/null
echo "You can close this window."
""")
        script.chmod(0o755)
        subprocess.run(["open", "-a", "Terminal", script], stdin=subprocess.DEVNULL, capture_output=True)

    def show(self, part, text):
        with self.said.open("a", encoding="utf-8") as file:
            file.write(f"{part:4.0%}  {text}\n")

    def closed(self):
        return False

    def close(self):
        shutil.rmtree(self.folder, ignore_errors=True)


class Lines(Screen):
    """In a terminal, without a desktop"""

    def line(self, words):
        try:
            return input(words).strip()
        except EOFError:
            return None

    def pick(self, text, rows, at=0):
        print(f"\n{text}\n")
        for number, row in enumerate(rows, 1):
            print(f"  {number:2}  {row}")
        while True:
            said = self.line(f"\nNumber (Enter: {at + 1}, q: close) ")
            if said is None or said.lower() == "q":
                return None
            if not said:
                return at
            if said.isdecimal() and 1 <= int(said) <= len(rows):
                return int(said) - 1

    def file(self, text, kinds):
        said = self.line(f"{text}\nPath: ")
        return os.path.expanduser(said.strip("'\"")) if said else None

    def folder(self, text, at):
        return self.file(text, ())

    def tell(self, text):
        print(f"\n{text}", flush=True)


def here(title):
    terminal = sys.stdin is not None and sys.stdin.isatty() and sys.stdout.isatty()
    if sys.platform == "darwin":
        return Lines(title) if terminal and os.environ.get("SSH_CONNECTION") else Mac(title)
    if os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY"):
        kde = "KDE" in os.environ.get("XDG_CURRENT_DESKTOP", "").upper().split(":")
        for kind in (KDialog, Zenity) if kde else (Zenity, KDialog):
            if shutil.which(kind.program):
                return kind(title)
    return Lines(title) if terminal else None
