"""Where a game keeps its files on Linux and macOS: one folder that the player chooses at the first start, finds again and can move. What GameFolder.cs
does on Windows, with the same rules.

`cache` in it is what the setup made and can make again (cache/setup/setup.lock is held while the game or its setup runs), disc.txt holds the path of the
disc image, and everything else belongs to the player. That part is copied, compared and only then deleted."""
import os
from pathlib import Path
import shutil
import subprocess
import sys

import setup_kit as kit

ABOUT = "About this folder.txt"  # the start program writes it; its first line is the game's title
UNFINISHED, LEFT = "unfinished move.txt", "moved away.txt"  # no folder with one of these is an installation


class Unfit(RuntimeError):
    """Why a folder cannot be used"""


def size(count):
    return f"{count >> 30} GB" if count >= 10 << 30 else f"{count / (1 << 30):.1f} GB"


def existing(folder):
    while not folder.is_dir() and folder != folder.parent:
        folder = folder.parent
    return folder


def empty(folder):
    return not folder.exists() or folder.is_dir() and not any(folder.iterdir())


def within(path, folder):
    return path == folder or folder in path.parents


def files_of(folder):
    """Everything in it but folders, links as they are"""
    return [Path(at, name) for at, folders, names in os.walk(folder) for name in (*names, *(f for f in folders if Path(at, f).is_symlink()))]


def usable(folder):
    """Whether files can be made there and programs start. What this makes to find out, it takes away again."""
    made = next((p for p in reversed((folder, *folder.parents)) if not p.exists()), None)
    test = folder / f"test-{os.getpid()}"
    try:
        folder.mkdir(parents=True, exist_ok=True)
        test.write_text("#!/bin/sh\nexit 0\n")
        test.chmod(0o755)
        if os.name != "nt" and subprocess.run([test], stdin=subprocess.DEVNULL, capture_output=True).returncode:
            return "No program can start"
        return None
    except PermissionError:
        return "No program can start" if test.exists() else "No files can be made"
    except OSError:
        return "No files can be made"
    finally:
        try:
            test.unlink(missing_ok=True)
            while made and within(folder, made):
                folder.rmdir()
                folder = folder.parent
        except OSError:
            pass


def title_in(folder):
    """The title in the text that the start program leaves in a game's folder, or None. It counts before the memory cards, which a player can rename."""
    try:
        return (folder / ABOUT).read_text(encoding="utf-8-sig", errors="replace").partition("\n")[0].strip() or None
    except OSError:
        return None


class GameFolder:
    """title: of the game. name: of the folder. card: the memory card's file. needed, kept: bytes for the setup, and what stays. beside: where a folder next to the program would lie"""

    def __init__(self, title, name, card, needed, kept, beside=None, home=None):
        self.name, self.card, self.needed, self.kept = name, card, needed, kept
        self.title = title
        home = Path(home or Path.home())
        given = os.environ.get("XDG_DATA_HOME", "")
        self.local = home / "Library/Application Support" if sys.platform == "darwin" else Path(given) if given.startswith("/") else home / ".local/share"
        self.home, self.usual, self.beside = home, self.local / name, beside and Path(beside) / name
        self.note = self.local / f"{name}.txt"  # holds the chosen folder, for a program that was updated or moved

    def ours(self, folder):
        if not folder.is_dir() or (folder / UNFINISHED).exists() or (folder / LEFT).exists() or self.others(folder):
            return False
        if not (folder / self.card).exists() and title_in(folder) is None and any(folder.glob("*.ps2")):  # another game's: files of the same names, but its own memory card
            return False
        return any((folder / mark).exists() for mark in (self.card, "cache", "keys.ini", "disc.txt"))

    def others(self, folder):
        """Whether this is the folder of another game of this kind: its text names another one, or it has no such text and only other memory cards beside
        what every such game leaves. Loose memory cards alone, as an emulator keeps them, are no such folder."""
        if not folder.is_dir() or (folder / UNFINISHED).exists() or (folder / self.card).exists():
            return False
        whose = title_in(folder)
        if whose is not None:
            return whose != self.title
        return any(folder.glob("*.ps2")) and any((folder / mark).exists() for mark in ("keys.ini", "disc.txt", "cache"))

    def foreign(self, folder):
        """Why a folder that is or lies in the one of another game cannot be used, or None. Moved or deleted together with it, this game's files would be gone."""
        for at in (folder, *folder.parents):
            try:
                if at == folder and self.ours(at):
                    return None
                if self.others(at):
                    return f"These are the files of another game: {at}"
            except OSError:
                pass  # a folder above that only others may read
        return None

    def noted(self):
        try:
            folder = Path(self.note.read_text(encoding="utf-8").strip("\r\n"))
            return folder if folder.is_absolute() else None
        except (OSError, ValueError):
            return None

    def find(self):
        """The folder in use, or None: beside the program, the chosen one, then the usual place"""
        try:
            return next((f for f in (self.beside, self.noted(), self.usual) if f and self.ours(f)), None)
        except PermissionError:
            return None

    def remember(self, folder):
        if folder == self.usual:
            self.note.unlink(missing_ok=True)
        elif self.noted() != folder:
            self.local.mkdir(parents=True, exist_ok=True)
            self.note.write_text(f"{folder}\n", encoding="utf-8")

    def fitting(self, typed):
        """The folder for what the player picked: never loose files among others, so that deleting the folder removes the game and nothing else"""
        folder = Path(os.path.abspath(os.path.expanduser(typed)))
        if folder in (Path(folder.anchor), self.home) or not empty(folder) and not self.ours(folder) and not (folder / UNFINISHED).exists():
            folder /= self.name
        return folder

    def problem(self, folder, needed):
        """Why this folder cannot be used, or None"""
        if any(c in ';:"\\$`\n\t' for c in folder.as_posix()[len(folder.anchor):]):
            return "The build tools cannot work in a folder with one of these in its name: ; : \" \\ $ `"
        try:
            free = shutil.disk_usage(existing(folder)).free
        except OSError as error:
            return f"This drive cannot be read: {error.strerror}"
        return f"Too little space: {size(needed)} needed, {size(free)} free in {existing(folder)}" if free < needed else None

    def choose(self, typed):
        """The checked folder for the first start, or Unfit"""
        folder = self.fitting(typed)
        known = self.ours(folder)
        problem = self.problem(folder, 0 if known else self.needed) or self.foreign(folder) or (None if known or empty(folder) else f"There are already other files in {folder}")
        if not problem and (wrong := usable(folder)):
            problem = f"{wrong} in {folder}"
        if problem:
            raise Unfit(f"{problem}. Please choose another folder")
        return folder

    def unmovable(self, old, new):
        if old == new:
            return "The files are already there"
        if within(new, old) or within(old, new):
            return "One of the two folders would lie inside the other"
        if not empty(new) and not (new / UNFINISHED).exists():
            return f"There are already files in {new}"
        return None

    def move(self, old, typed, say=print):
        """Until the new folder is complete and remembered, the old one stays as it is, and an error takes the new one away again. Returns the new folder."""
        new = self.fitting(typed)
        problem = self.unmovable(old, new) or self.problem(new, 0) or self.foreign(new)
        if not problem and (wrong := usable(new)):
            problem = f"{wrong} in {new}"
        if problem:
            raise Unfit(problem)
        lock = old / "cache/setup/setup.lock"
        with open(lock if lock.is_file() else os.devnull, "a+b") as file:
            if lock.is_file() and not kit.grab(file):  # held until the files are moved, so that no game starts meanwhile
                raise kit.Running
            if existing(new).stat().st_dev == old.stat().st_dev:
                clear(new)
                if new.exists():
                    new.rmdir()
                new.parent.mkdir(parents=True, exist_ok=True)
                old.rename(new)
                try:
                    self.remember(new)
                except OSError:
                    new.rename(old)
                    raise
            else:
                self.copy(old, new, say)
        image = new / "disc.txt"  # the disc image may lie in the folder itself
        said = Path(os.fsdecode(image.read_bytes()).strip("\r\n")) if image.is_file() else None
        if said and within(said, old):
            image.write_bytes(os.fsencode(new / said.relative_to(old)) + b"\n")
        return new

    def copy(self, old, new, say):
        """To another drive"""
        every = files_of(old)
        total = sum(f.lstat().st_size for f in every) + (100 << 20)
        if problem := self.problem(new, total):
            raise Unfit(problem)
        there, own = new.exists(), [f.relative_to(old) for f in every if not within(f, old / "cache")]
        clear(new)
        try:
            new.mkdir(parents=True, exist_ok=True)
            (new / UNFINISHED).write_text(f"These are copies. The game's files are still in {old}\n", encoding="utf-8")
            say(f"Copying the game's files, {size(total)}")
            shutil.copytree(old, new, symlinks=True, dirs_exist_ok=True)
            for file in own:
                if (old / file).is_symlink() != (new / file).is_symlink() or (old / file).is_file() and kit.digest(old / file) != kit.digest(new / file):
                    raise OSError(f"The copy of {file} differs from the original")
            self.remember(new)
            (new / UNFINISHED).unlink()  # from here on the new folder counts
        except BaseException:
            clear(new)
            if not there and new.exists():
                new.rmdir()
            self.remember(old)
            raise
        say("Deleting the old folder")
        try:
            (old / LEFT).write_text(f"The game's files are now in {new}\n", encoding="utf-8")
        except OSError:
            pass
        shutil.rmtree(old, ignore_errors=True)
        if old.exists():
            say(f"Some files could not be deleted and are still in {old}")


def clear(folder):
    """Takes away what a move left that was cut off. Everything else in a folder is refused before."""
    if not (folder / UNFINISHED).exists():
        return
    for entry in folder.iterdir():
        if entry.is_dir() and not entry.is_symlink():
            shutil.rmtree(entry)
        elif entry.name != UNFINISHED:
            entry.unlink()
    (folder / UNFINISHED).unlink()  # last, so that a half-cleared folder is still known as one
