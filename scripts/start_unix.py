"""The start program of a game on Linux and macOS: what StartProgram.cs does on Windows, with the same options, exit codes and lines for a launcher.

It asks for the disc image, the settings and the folder, remembers them, and hands over to the game's own setup, tools/desktop.py. The names of the game
stand in start.json, which scripts/start_program.py writes from the profile. AppRun starts this program, which lies in a folder of its own
(start/), so that a game's own setup in tools/ can have files of the same names. docs/start-program.md says what the parts expect
of each other. It works with every Python from 3.9 on: that one comes with Apple's tools."""
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parent))  # an isolated Python does not add it
import dialogs  # noqa: E402
import game_disc  # noqa: E402
import game_folder  # noqa: E402
import setup_kit as kit  # noqa: E402
import start_choices  # noqa: E402
import together  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]


def beside():
    """The folder that the program lies in. None for an app: macOS may start it from a place that changes each time."""
    if sys.platform == "darwin":
        return None
    image, unpacked = os.environ.get("APPIMAGE"), os.environ.get("APPDIR")
    if image and unpacked and Path(unpacked).resolve() in ROOT.parents:  # and not those of a launcher that is an AppImage too
        return Path(image).parent
    return ROOT.parent.parent


def option(args, name):
    """The word after an option, or None. Another option is no value."""
    at = args.index(name) + 1 if name in args else len(args)
    return args[at] if at < len(args) and not args[at].startswith("--") else None


class StartProgram:
    def __init__(self, about, screen=None, home=None):
        self.about, self.title, self.version = about, about["title"], about["version"]
        self.folder = game_folder.GameFolder(self.title, about["folder"], about["card"], about["space"][0] << 20, about["space"][1] << 20, beside(), home)
        self.game = {"title": about["game"], "discs": about["discs"]}
        self._screen = screen

    @property
    def screen(self):
        self._screen = self._screen or dialogs.here(self.title)
        if not self._screen:
            raise RuntimeError("No question can be shown here: install zenity or kdialog, or start with --disc IMAGE (see --help)")
        return self._screen

    # --- words

    def help(self):
        kinds = ", ".join("." + kind for kind in self.about["images"])
        print(f"""{self.title} --disc IMAGE [--inspect-disc | --prepare | --direct]
  IMAGE is your own disc: {self.about['expected']} ({kinds})
  --inspect-disc only looks at the disc image, --prepare sets the game up without starting it, --direct starts it without any setup
  --settings shows the start window, also when it is switched off
  --move [DIR] moves the game's files to another folder; without DIR a window asks for it
  --where lists where the game's files are
  [--data-dir DIR] [--setup-dir DIR]""")

    def where(self, data, setup):
        at = data or self.folder.usual
        for name, place in (("Everything", ""), ("Memory card", self.about["card"]), ("Keys", "keys.ini"), ("Quick saves", "states"), ("Logs", "logs"), ("Compiled game", setup or "cache/setup")):
            print(f"{name:<19}{at / place}")
        if not data:
            print("Nothing is there yet. The first start asks for the folder.")

    def notes(self):
        return (f"{self.title}\n\nEverything of the game is in this folder: memory card, keys, quick saves, logs and the compiled game.\n"
                f"To remove the game, delete this folder. {self.folder.note} only says where the folder is, if it is there.\n"
                "To move it, choose that in the start window, or start the program with --move.\n"
                "To see the start window again after switching it off, start the program with --settings.\n")

    def reason(self, data, since):
        """What the setup that began then wrote at the end of its log, or None"""
        for log in sorted((data / "logs").glob("setup-*.log"), reverse=True):
            try:
                text = log.read_text(encoding="utf-8", errors="replace")
                if log.stat().st_mtime >= since - 2 and kit.STOPPED in text:
                    return text[text.rindex(kit.STOPPED):].strip()
            except OSError:
                pass
        return None

    # --- the disc image, the settings and the folder

    @staticmethod
    def remembered(data):
        """The disc image of the last time, or nothing"""
        try:
            return os.fsdecode((data / "disc.txt").read_bytes()).strip("\r\n")
        except OSError:
            return ""

    def wrong(self, image):
        """What is wrong with an image, or None"""
        if not image:
            return "Please choose your disc image first."
        if not Path(image).is_file():
            return f"There is no such file: {image}"
        try:
            game_disc.Disc(Path(image), self.game)
        except (kit.WrongDisc, OSError) as error:
            return str(error)
        return None

    def window(self, chosen, image, data):
        """The image to start with and the folder, or None when the player closed it. Only an image that fits lets the game start."""
        said, settings = self.wrong(image) if image else None, list(chosen)
        at = 1 if said or not image else 0
        while True:
            rows = ["Start the game", f"Disc image: {image or 'not chosen yet'}", *(f"{s.label}: {s.texts[s.chosen]}" for s in settings),
                    f"Show this window at every start: {'yes' if chosen.always else 'no'}", *([f"Move the game's files, which are in {data}"] if data else [])]
            words = "\n\n".join(filter(None, (said, f"Your disc image: {self.about['expected']}", self.about["note"], "Choose a line to change it.")))
            picked, said = self.screen.pick(words, rows, at), None
            if picked is None:
                return None
            at = picked
            if picked == 0:
                said = self.wrong(image)
                if not said:
                    return image, data
                at = 1
            elif picked == 1:
                if fresh := self.screen.file("Your disc image", self.about["images"]):
                    image = os.path.abspath(fresh)
                    said = self.wrong(image)
                    at = 1 if said else 0
            elif picked - 2 < len(settings):
                setting = settings[picked - 2]
                answer = self.screen.pick(setting.label, setting.texts, setting.chosen)
                setting.chosen = setting.chosen if answer is None else answer
            elif picked - 2 == len(settings):
                chosen.always = not chosen.always
            else:
                data = self.ask_to_move(data) or data

    def place(self):
        """The folder for the game's files at the first start, or None"""
        typed, said, gone = self.folder.usual, None, self.folder.noted()
        self.count_tools()
        while True:
            words = (f"Where should the game's files go?\n\nThe compiled game takes about {game_folder.size(self.folder.kept)}, and the setup needs {game_folder.size(self.folder.needed)} free. "
                     "Memory card, keys, quick saves and logs go into the same folder. Deleting it removes the game.")
            if gone:
                words += f"\nThe folder used so far is not there: {gone}"
            picked = self.screen.pick(f"{said}\n\n{words}" if said else words, [f"Use this folder: {typed}", "Choose another folder"], 1 if said else 0)
            if picked is None:
                return None
            if picked == 1:
                fresh = self.screen.folder("Folder for the game's files", game_folder.existing(Path(typed)))
                if not fresh:
                    continue
                typed = self.folder.fitting(fresh)
            try:
                folder = self.folder.choose(typed)
                if picked == 0:
                    return folder
                said = None
            except game_folder.Unfit as error:
                said = str(error)

    def count_tools(self):
        """A Linux system without build tools gets a set of its own, which needs room too"""
        file = ROOT / "tools/linux_tools.py"
        if sys.platform != "linux" or not file.is_file():
            return
        spec = importlib.util.spec_from_file_location("linux_tools", file)
        tools = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(tools)
        if tools.system_tools():
            self.folder.needed += tools.SPACE
            self.folder.kept += tools.STAYS

    def ask_to_move(self, data):
        fresh = self.screen.folder("New folder for the game's files", data.parent)
        if not fresh:
            return None
        try:
            new = self.folder.move(data, fresh)
        except (RuntimeError, OSError) as error:
            self.screen.tell(f"The files were not moved: {kit.reason(error)}.")
            return None
        self.screen.tell(f"The game's files are now in\n{new}" + (f"\n\nSome files could not be deleted and are still in\n{data}" if data.exists() else ""))
        return new

    # --- the start

    def setup(self, args, data):
        """The game's own setup, and in it the game. Returns its exit code, or 0 when the player closed the bar."""
        command = [sys.executable, "-I", "-X", "utf8", "-B", ROOT / "tools/desktop.py", *args]
        env = {**os.environ, self.about["variable"] + "_DATA": str(data)}
        if sys.stdout.isatty():
            with together.started(command, env=env) as part:
                return part.wait()
        bar = None
        with together.started(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace") as part:
            try:
                for line in part.stdout:
                    try:
                        print(line, end="", flush=True)
                    except OSError:
                        pass  # whoever started this program does not listen any more
                    step = re.match(r"progress (\d\.\d\d) (.*)", line)
                    if bar and bar.closed():
                        return 0  # the setup ends with this block, and goes on from there at the next start
                    if step and float(step[1]) < 1:
                        bar = bar or self.screen.progress()
                        bar.show(float(step[1]), step[2])
                    elif bar and step:
                        bar.close()
                        bar = None
                return part.wait()
            finally:
                if bar:
                    bar.close()

    def play(self, settings):
        """Started without options: a player sits there"""
        given = os.environ.get(self.about["variable"] + "_DATA")  # somebody chose the folder already: then it is neither asked for nor remembered
        data = Path(os.path.abspath(given)) if given else self.folder.find()
        lock = data and data / "cache/setup/setup.lock"
        if lock and lock.is_file():
            with lock.open("a+b") as file:  # before the window: what it keeps would be lost when the game ends
                if not kit.grab(file):
                    raise kit.Running
        chosen = start_choices.Choices(self.title, self.about["list"], self.about["own"])
        image = ""
        if data:
            chosen.load(data / "start.txt", data / "keys.ini")
            image = self.remembered(data)
        if settings or chosen.always or self.wrong(image) or sys.platform == "darwin" and self.screen.held():
            answer = self.window(chosen, image, data)
            if not answer:
                return 0
            image, data = answer
        if not data:
            data = self.place()
            if not data:
                return 0
            self.folder.remember(data)
        data.mkdir(parents=True, exist_ok=True)
        (data / "disc.txt").write_bytes(os.fsencode(image) + b"\n")
        (data / game_folder.ABOUT).write_text(self.notes(), encoding="utf-8")
        if unkept := chosen.save(data / "start.txt", data / "keys.ini"):
            print(unkept, file=sys.stderr)
        print(f"The game's files are in {data}\nTo move them or to see the start window again, start this program with --settings.", flush=True)
        began = time.time()
        code = self.setup(["--disc", image, *chosen.arguments()], data)
        if code == kit.RUNNING:
            raise kit.Running
        if code:
            logs, reason = data / "logs", self.reason(data, began)
            words = f"{reason}\n\nThis is also in the newest file in {logs}" if reason else f"{self.title} stopped with an error. The newest file in {logs} says why."
            if reason and re.search(r"drive is full|too little space|free space|not enough space", reason, re.I):
                words += "\n\nTo move the game's files to another drive, choose that in the start window."
            self.screen.tell(words)
        return code

    def run(self, args):
        if "--version" in args:
            print(f"{self.title} {self.version}")
            return 0
        if "--help" in args or "-h" in args:
            self.help()
            return 0
        settings, args = "--settings" in args, [a for a in args if a != "--settings"]
        moving, player = "--move" in args, not args
        try:
            if player:
                return self.play(settings)
            given = option(args, "--data-dir") or os.environ.get(self.about["variable"] + "_DATA")
            data = Path(os.path.abspath(given)) if given else self.folder.find()
            if "--where" in args:
                self.where(data, option(args, "--setup-dir"))
                return 0
            if moving:
                if not data or not data.is_dir():
                    raise RuntimeError("There are no files of the game to move yet")
                if new := option(args, "--move"):
                    print(f"The game's files are in {self.folder.move(data, new)}")
                else:
                    self.ask_to_move(data)
                return 0
            data = data or self.folder.usual
            image = option(args, "--disc")
            if not image and "--disc" not in args and "--inspect-disc" not in args and (data / "disc.txt").is_file():  # only options: the image of the last time
                image = self.remembered(data)
                args += ["--disc", image]
            if not image:
                raise RuntimeError("No disc image known yet: add --disc IMAGE, or start once without options and choose it")
            if wrong := self.wrong(image):
                raise kit.WrongDisc(wrong)
            if "--inspect-disc" in args:
                print(game_disc.Disc(Path(image), self.game).edition["serial"])
                return 0
        except kit.Running as error:
            return self.failed(error, player or moving and len(args) == 1, kit.RUNNING)
        except (RuntimeError, ValueError, OSError) as error:
            if isinstance(error, kit.WrongDisc) and "--prepare" in args:
                print("wrong-input game " + " ".join(str(error).split()), flush=True)  # RecompLauncher asks again
            return self.failed(error, player or moving and len(args) == 1)
        # Nothing is left to do here afterwards, so the setup takes this program's place: its exit code, its end and its output are the caller's.
        sys.stdout.flush()
        os.environ[self.about["variable"] + "_DATA"] = str(data)
        command = [sys.executable, "-I", "-X", "utf8", "-B", str(ROOT / "tools/desktop.py"), *args]
        if os.name == "nt":
            return subprocess.run(command, stdin=subprocess.DEVNULL).returncode
        os.dup2(os.open(os.devnull, os.O_RDONLY), 0)
        os.execv(command[0], command)

    def failed(self, error, shown, code=kit.FAILED):
        said = kit.reason(error)
        print(f"Error: {said}", file=sys.stderr, flush=True)
        if shown and not isinstance(error, dialogs.Unshown):
            try:
                self.screen.tell(said)
            except (RuntimeError, OSError):
                pass
        return code


def main():
    about = json.loads((ROOT / "start.json").read_text(encoding="utf-8"))
    sys.exit(StartProgram(about).run(sys.argv[1:]))


if __name__ == "__main__":
    main()
