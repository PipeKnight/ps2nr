"""Is this image a disc of the game? For the shared setup (desktop.py) and for the start program on Linux and macOS (start_unix.py). DiscImage.cs is the
same for Windows. game: {"title": words, "discs": [{"serial": "SLES-00000", "programs": ["SLES_000.00"]}]}"""
import os
import re
import shutil

import disc as discs
import setup_kit as kit

SLACK = 512  # sectors. The list of a CD can name some behind its last file that no copy has


class RawSectors:
    """The data of a CD copied with 2352 bytes for each sector, read like a plain image. start: where the 2048 bytes of a sector begin"""

    def __init__(self, file, start):
        self.file, self.start, self.at = file, start, 0

    def seek(self, at):
        self.at = at

    def read(self, count):
        parts = []
        while count > 0:
            inside = self.at % discs.SECTOR
            self.file.seek(self.at // discs.SECTOR * discs.RAW_SECTOR + self.start + inside)
            part = self.file.read(min(count, discs.SECTOR - inside))
            if not part:
                break
            parts.append(part)
            self.at += len(part)
            count -= len(part)
        return b"".join(parts)

    def close(self):
        self.file.close()


def open_image(path):
    """The image, and whether it has raw sectors"""
    file = open(path, "rb")
    head = file.read(16)
    if len(head) < 16 or head[:12] != discs.SYNC:
        file.close()
        return discs.Image(str(path)), False
    image = discs.Image.__new__(discs.Image)  # a CD has one layer only
    image.path, image.file, image.size = str(path), RawSectors(file, 16 if head[15] == 1 else 24), os.path.getsize(path) // discs.RAW_SECTOR * discs.SECTOR
    image.layers = [discs.Layer(0, 0, image.pvd(16))]
    return image, True


class Disc:
    """The image, if it is a disc of this game. Everything else is WrongDisc, in words for the player."""

    def __init__(self, path, game):
        self.path = path
        try:
            self.image, self.raw = open_image(path)
            entry = self.image.find("SYSTEM.CNF")
            if not entry:
                raise kit.WrongDisc("This is not a PlayStation 2 game disc: it has no SYSTEM.CNF")
            text = self.read(entry).decode("ascii", "replace").replace("\r", "\n")
            boot = re.search(r"^\W*BOOT2\s*=\s*cdrom0:\s*[\\/]*([^;\s]+)", text, re.M | re.I)
            if not boot:
                raise kit.WrongDisc("This is a PlayStation 1 disc" if re.search(r"^\W*BOOT\s*=", text, re.M | re.I) else "This is not a PlayStation 2 game disc: it names no program to start")
            self.program = boot[1].upper()
            self.edition = next((d for d in game["discs"] if self.program in d["programs"]), None)
            if not self.edition:
                raise kit.WrongDisc(f"This is not a disc that {game['title']} can use. It starts {self.program}; expected is {' or '.join(d['serial'] for d in game['discs'])}")
            missing = self.image.layers[0].sectors - self.image.size // 2048
            if missing > SLACK:
                raise kit.WrongDisc(f"The disc image is not complete: {missing >> 9} MB are missing at its end. Copy it again")
            program = self.image.find(self.program)
            self.elf = self.read(program) if program else b""
            if self.elf[:4] != b"\x7fELF":
                raise kit.WrongDisc(f"The disc image is damaged: {self.program} is not a program")
            self.image.file.close()
        except SystemExit as error:  # disc.py ends with the reason
            raise kit.WrongDisc(f"The disc image cannot be read: {error}") from None

    def later(self, folder, programs):
        """The code that the game loads after its boot program, in folder, and the translator's options for it: relocatable modules (SNR2, xff2), if the
        boot program knows such, and the programs that the profile names. What a game unpacks in memory is not on the disc in this form."""
        options = []
        for name in "modules", "programs":
            shutil.rmtree(folder / name, ignore_errors=True)  # of a setup that was closed
        self.image, _ = open_image(self.path)
        try:
            if b"SNR2" in self.elf or b"xff2" in self.elf:
                discs.modules(self.image, str(folder / "modules"))
                if any((folder / "modules").iterdir()):
                    options += ["--modules", folder / "modules"]
            for name in programs:
                entry = self.image.find(name)
                if not entry:
                    print(f"{name} is not on this disc", flush=True)  # another edition can have it
                    continue
                data = self.read(entry)
                if data[:4] != b"\x7fELF":
                    raise kit.WrongDisc(f"The disc image is damaged: {name} is not a program")
                (folder / "programs").mkdir(parents=True, exist_ok=True)
                (folder / "programs" / entry[0].split("/")[-1].upper()).write_bytes(data)
            if (folder / "programs").is_dir():
                options += ["--programs", folder / "programs"]
        except SystemExit as error:  # disc.py ends with the reason
            raise kit.WrongDisc(f"The disc image cannot be read: {error}") from None
        finally:
            self.image.file.close()
        return options

    def read(self, entry):
        self.image.file.seek(entry[2] * 2048)
        data = self.image.file.read(entry[3])
        if len(data) < entry[3]:
            raise kit.WrongDisc("The disc image is not complete. Copy it again")
        return data
