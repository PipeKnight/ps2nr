"""The settings before the game on Linux and macOS: what StartWindow.cs does on Windows, without the window itself. dialogs.py shows them.

There are two kinds. The settings of the list that scripts/start_settings.py printed are lines of keys.ini, the same ones that F1 shows and writes; only
one that the player changes is written. A setting of the game's own has options for its setup instead and is kept in start.txt."""
import os
from pathlib import Path
import re

MARK = "# written by the app before the first start"  # the game adds the rest of the file then


def squash(text):
    """A name or a value as the game compares it (host/keymap.cpp): without regard to case, blanks and signs"""
    return "".join(c for c in text.lower() if c in "0123456789abcdefghijklmnopqrstuvwxyz")


def same(a, b):
    a, b = squash(a), squash(b)
    return a == b or (a, b) in (("1", "on"), ("0", "off"))


# keys.ini as the game reads and changes it: the last line of a name counts, everything else stays as it is. Latin-1 gives every byte back as it was.

def names(row, name):
    row = row.strip()
    return bool(row) and row[0] not in "#;[" and row.find("=") > 0 and squash(row[:row.find("=")]) == squash(name)


def value_of(text, name):
    found = None
    for row in text.split("\n"):
        if names(row, name):
            found = row[row.find("=") + 1:].split(" #")[0].strip()
    return found


def with_value(text, name, value):
    line, rows = f"{name} = {value}", text.split("\n")
    at = max((i for i, row in enumerate(rows) if names(row, name)), default=None)
    if at is not None:
        rows[at] = line + ("\r" if rows[at].endswith("\r") else "")
    elif not rows[-1]:
        rows.insert(len(rows) - 1, line)
    else:
        rows += [line, ""]
    return "\n".join(rows)


def read(file):
    return file.read_bytes().decode("latin-1") if file.is_file() else ""


def write(file, text):
    """Under another name first, so that a full drive or a power cut leaves the old file"""
    file.parent.mkdir(parents=True, exist_ok=True)
    part = file.with_name(file.name + ".new")
    try:
        part.write_bytes(text.encode("latin-1"))
        os.replace(part, file)
    except OSError:
        part.unlink(missing_ok=True)
        raise


class Setting:
    """One of the game's own. choices: [words] or [words, options]; the first one counts without a file."""

    def __init__(self, name, label, choices):
        self.name, self.label, self.chosen = name, label, 0
        self.texts = [c[0] for c in choices]
        self.options = [c[1] if len(c) > 1 else "" for c in choices]


class Kept(Setting):
    """A line of keys.ini"""

    def __init__(self, name, label):
        super().__init__(name, label, [])
        self.values, self.words, self.preset, self.unset, self.older = [], [], None, "", None

    def say(self, part):
        if part[0] == "default":
            self.preset = part[1]
        elif part[0] == "unset":
            self.unset = part[1]
        elif part[0] == "older":
            self.older = part[1:4]
        elif part[0] == "choice":
            self.values.append(part[1])
            self.words.append(part[2])
        else:
            raise ValueError(f"the list of settings has a line that this program does not know: {part[0]}")

    def read(self, text):
        now, old = value_of(text, self.name), self.older and value_of(text, self.older[0])
        # The game keeps both in step. When they disagree, somebody changed the older one later, and the game goes by that one.
        if old is not None and (now is None or same(old, self.older[1]) != same(now, self.older[2])):
            now = self.older[2] if same(old, self.older[1]) else self.values[0]
        if now is None:
            at = self.values.index(self.preset) if self.preset is not None else -1
        else:
            at = next((i for i, value in enumerate(self.values) if same(now, value)), -1)
        self.texts, self.shown = list(self.words), list(self.values)
        if at < 0:  # nothing chosen yet, or something that only F1 offers
            self.texts.insert(0, self.unset if now is None else f"As set in the game: {now}")
            self.shown.insert(0, None)
            at = 0
        self.chosen = self.before = at

    def write(self, text):
        value = self.shown[self.chosen]
        if self.chosen == self.before or value is None:
            return text
        text = with_value(text, self.name, value)
        if self.older and value_of(text, self.older[0]) is not None:
            text = with_value(text, self.older[0], self.older[1] if value == self.older[2] else "off")
        return text


class Choices:
    """All settings of a game. always: whether the window comes at every start"""

    def __init__(self, title, listed, own):
        self.title, self.always, kept = title, True, []
        for line in re.split(r"[\r\n]+", listed):
            part = line.split("\t")
            if part[0] == "setting":
                kept.append(Kept(part[1], part[2]))
            elif line:
                kept[-1].say(part)
        self.kept, self.own = kept, [Setting(s["name"], s["label"], s["choices"]) for s in own]
        for setting in kept:
            setting.read("")

    def __iter__(self):
        return iter([*self.kept, *self.own])

    def load(self, file, keys):
        """The file keeps the options, not the number of a line, so a newer version may offer more or order them anew. What it does not know is left out."""
        text = read(Path(keys))
        for setting in self.kept:
            setting.read(text)
        if not Path(file).is_file():
            return
        for line in Path(file).read_text(encoding="utf-8-sig", errors="replace").splitlines():
            name, sign, value = (part.strip() for part in line.partition("="))
            if sign and name == "window":
                self.always = value != "off"
            for setting in self.own:
                if sign and setting.name == name:
                    setting.chosen = setting.options.index(value) if value in setting.options else 0

    def save(self, file, keys):
        """What could not be kept, or None. The game can start either way."""
        lines = [f"# What the start window of {self.title} remembers. Deleting this file brings the window and its first settings back.",
                 f"window = {'on' if self.always else 'off'}", *(f"{s.name} = {s.options[s.chosen]}" for s in self.own)]
        try:
            Path(file).write_text("\n".join(lines) + "\n", encoding="utf-8")
            first = text = read(Path(keys)) or MARK + "\n"
            for setting in self.kept:
                text = setting.write(text)
            if text != first:
                write(Path(keys), text)
        except OSError as error:
            return f"The settings could not be kept: {error}"
        return None

    def arguments(self):
        """The options of the game's own settings, for its setup"""
        return [word for s in self.own for word in s.options[s.chosen].split()]
