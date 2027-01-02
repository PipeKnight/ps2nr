"""What the setup of every game does in the same way: one setup at a time, a log, one bar, and a list of the finished files.

A game's setup (tools/desktop.py) runs its work through run():

    setup_kit.run("Some Game", prepare, work)       ends the program with the exit codes of docs/start-program.md

and inside it uses holding(), Log and Bar, and for the finished build finish() and finished(). together.py starts its parts, and patience.py waits for
them. Everything here came out of faults in released ports (MIT, PipeKnight). No game data is needed for any of it: tests/setup_parts.py."""
import contextlib
import errno
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import time

FAILED, RUNNING, NEED_TOOLS = 1, 3, 8  # exit codes, docs/start-program.md
STOPPED = "The setup stopped: "  # the start program looks for these words in the log


class WrongDisc(ValueError):
    """Another game's disc, or an edition that is not supported. A launcher asks for the image again."""


class ToolsGone(Exception):
    """The game has to be compiled again, and the tools for it were deleted. The start program fetches them and starts the setup once more."""


class Running(RuntimeError):
    def __init__(self):
        super().__init__("The game or its setup is already running. Close it before you start it again.")


def reason(error):
    """An error in words for a player"""
    if isinstance(error, OSError) and (error.errno == errno.ENOSPC or getattr(error, "winerror", None) in (39, 112)):
        return "The drive is full. Make some room and start again; the setup goes on where it was"
    if isinstance(error, subprocess.TimeoutExpired):
        return f"{Path(str(error.cmd[0])).name} showed nothing new for {error.timeout / 60:.0f} minutes, so it was ended"
    if isinstance(error, subprocess.CalledProcessError):
        return f"{Path(str(error.cmd[0] if isinstance(error.cmd, (list, tuple)) else error.cmd)).name} ended with code {error.returncode}"
    if isinstance(error, KeyboardInterrupt):
        return "It was interrupted"
    return str(error) or type(error).__name__


def run(title, prepare, work):
    """Runs work() and ends the program with the right exit code. prepare: a launcher started it with --prepare, so a wrong disc is said in its words."""
    try:
        work()
    except ToolsGone:
        sys.exit(NEED_TOOLS)
    except Running as error:
        print(f"{title}: {error}", file=sys.stderr)
        sys.exit(RUNNING)
    except KeyboardInterrupt:
        sys.exit(FAILED)
    except (RuntimeError, ValueError, OSError, subprocess.SubprocessError) as error:
        if prepare and isinstance(error, WrongDisc):
            print("wrong-input game " + " ".join(str(error).split()), flush=True)
        sys.stdout.flush()
        sys.exit(f"{title}: {reason(error)}")


def grab(file):
    """Locks the first byte of an open file; False if another program holds it. The system gives it back when that program ends, however it ends."""
    try:
        if os.name == "nt":
            import msvcrt
            file.seek(0)
            msvcrt.locking(file.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.flock(file, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError as error:
        if error.errno in (errno.EACCES, errno.EAGAIN, errno.EDEADLK):
            return False
        print(f"This drive cannot keep a second start away ({error.strerror})", flush=True)  # some network drives; the engine still guards the memory card
    return True


@contextlib.contextmanager
def holding(folder):
    """For as long as a setup or the game runs: a second one ends at once with Running. folder is cache/setup; the start program looks at the same file
    before it moves anything."""
    folder.mkdir(parents=True, exist_ok=True)
    with (folder / "setup.lock").open("a+b") as file:
        for attempt in range(10):  # the start program may just be looking
            if grab(file):
                break
            time.sleep(0.1)
        else:
            raise Running
        yield


class Bar:
    """The lines that a launcher shows as a bar: progress 0.25 TEXT. It never goes back. start: how much of it the download of the tools has used already,
    the text of SOME_GAME_SETUP_FROM, if there is one."""

    def __init__(self, start=None):
        try:
            self.start = min(max(float(start or 0), 0.0), 0.9)
        except ValueError:
            self.start = 0.0
        if self.start != self.start:  # nan
            self.start = 0.0
        self.now = 0.0

    def __call__(self, part, text):
        self.now = max(self.now, self.start + (1 - self.start) * min(max(part, 0.0), 1.0))
        print(f"progress {self.now:.2f} {' '.join(text.split())}", flush=True)


def free_memory():
    """Bytes that programs can still have, or None where that is not known"""
    try:
        if os.name == "nt":
            import ctypes
            status = (ctypes.c_uint64 * 8)(64)  # MEMORYSTATUSEX: its own length, then the whole memory and what is free of it
            return status[2] if ctypes.WinDLL("kernel32").GlobalMemoryStatusEx(status) else None
        return int(re.search(r"^MemAvailable:\s*(\d+) kB", Path("/proc/meminfo").read_text(), re.M)[1]) << 10
    except (OSError, TypeError):
        return None


def compile_jobs(memory=None, processors=None):
    """How many compilers at the same time: six at most. The largest one seen took 350 MB, so each gets 512 MB of the free memory."""
    memory = free_memory() if memory is None else memory
    return max(1, min(6, processors or os.cpu_count() or 1, memory // (512 << 20) if memory else 6))


def system():
    """The system, its processors and its memory, for the log. Nothing that names the player."""
    try:
        name = re.search(r'^PRETTY_NAME="?([^"\n]*)', Path("/etc/os-release").read_text(encoding="utf-8"), re.M)[1]
    except (OSError, TypeError):
        name = platform.platform()
    free = free_memory()
    return f"{name}, {platform.machine()}, {os.cpu_count()} processors" + (f", {free >> 20} MB of memory free" if free else "")


class Log:
    """What the setup prints goes into a file too, because a launcher may show only that it failed. A failure ends it with the reason."""

    def __init__(self, folder, title):
        self.path, self.title, self.screen = folder / time.strftime("setup-%Y%m%d-%H%M%S.log"), title, sys.stdout

    def __enter__(self):
        self.path.parent.mkdir(parents=True, exist_ok=True)
        self.file = self.path.open("a", encoding="utf-8", errors="replace")
        self.write_only(f"{self.title}, setup, {time.strftime('%Y-%m-%d %H:%M:%S')}\n{system()}\n")
        sys.stdout = self
        return self

    def write_only(self, text):
        with contextlib.suppress(OSError):  # a full drive: the step that needs the room says so
            self.file.write(text)
            self.file.flush()

    def write(self, text):
        self.write_only(text)
        return self.screen.write(text)

    def flush(self):
        self.screen.flush()

    def __exit__(self, kind, error, trace):
        sys.stdout = self.screen
        if error and not isinstance(error, ToolsGone):
            self.write_only(f"{STOPPED}{reason(error)}\n")
        with contextlib.suppress(OSError):
            self.file.close()
        if isinstance(error, ToolsGone):  # nothing failed; the setup begins once more
            self.path.unlink(missing_ok=True)
        elif error:
            print(f"Setup log: {self.path}", flush=True)


def digest(path):
    value = hashlib.sha256()
    with open(path, "rb") as file:
        while block := file.read(1 << 20):
            value.update(block)
    return value.hexdigest()


def finish(build, files):
    """Writes down the finished files of a build, in one step at the very end. Whatever breaks off before leaves no finished build."""
    part = build / "ready.part"
    part.write_text(json.dumps({Path(f).relative_to(build).as_posix(): digest(f) for f in files}, indent=2), encoding="utf-8")
    part.replace(build / "ready.json")


def finished(build, *needed):
    """Whether a build is complete and unchanged. needed: names that its list has to hold"""
    try:
        files = json.loads((build / "ready.json").read_text(encoding="utf-8"))
        return bool(files) and all(name in files for name in needed) and all(digest(build / name) == value for name, value in files.items())
    except (OSError, ValueError, AttributeError, TypeError):
        return False


def begin(build):
    """Before a build is made again: from here on it is not finished, and nothing of an interrupted clean-up comes back into it."""
    for name in ("ready.json", "ready.part"):
        (build / name).unlink(missing_ok=True)
    for name in ("spare", "spent"):
        shutil.rmtree(build / name, ignore_errors=True)


@contextlib.contextmanager
def scratch(folder, prefix):
    """A folder for the time being. What cannot be deleted at once stays, and clean-ups look for the prefix. tempfile does this only since Python 3.10."""
    place = tempfile.mkdtemp(dir=folder, prefix=prefix)
    try:
        yield place
    finally:
        shutil.rmtree(place, ignore_errors=True)


def drop(build, names, works):
    """Deletes what only the compiler needed, if the game starts without it. Until works() has said so everything is only moved aside, and it comes back
    when the game does not start. Whatever a crash interrupts goes on at the next call. Returns whether the files are gone."""
    spare, spent = build / "spare", build / "spent"
    try:
        for name in names:
            if (build / name).exists() and not (spare / name).exists():
                (spare / name).parent.mkdir(parents=True, exist_ok=True)
                (build / name).rename(spare / name)
        gone = bool(works())
        if gone and spare.exists():
            shutil.rmtree(spent, ignore_errors=True)
            spare.rename(spent)  # from here on nothing comes back
    except OSError:  # a full drive, or a virus scanner that holds a file
        gone = False
    if not gone:
        for name in names:
            with contextlib.suppress(OSError):  # the game does not need it, and an update builds in a new folder
                if (spare / name).exists() and not (build / name).exists():
                    (build / name).parent.mkdir(parents=True, exist_ok=True)
                    (spare / name).rename(build / name)
        if not any(f.is_file() for f in spare.rglob("*")):
            shutil.rmtree(spare, ignore_errors=True)
    shutil.rmtree(spent, ignore_errors=True)
    return gone


def only(base, build):
    """Deletes the other builds: an update leaves the former one, and a setup that broke off an unfinished one. Only for the one who holds the lock.
    The name of a build is 20 hexadecimal digits; nothing else is touched."""
    for old in base.iterdir():
        if old != build and re.fullmatch("[0-9a-f]{20}", old.name) and old.is_dir() and not old.is_symlink():
            shutil.rmtree(old, ignore_errors=True)
